#include "desktop_application.h"
#include "common/error.h"
#include "common/protocol_key.h"
#include "common/text_encoding.h"
#include "core/service_runtime.h"
#include "driver/process/process_watch.h"
#include <json.hpp>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace std;

chrono::steady_clock::time_point desktop_application::get_start_deadline(chrono::steady_clock::time_point now)
{
    auto timeout = chrono::duration_cast<chrono::steady_clock::duration>(START_TIMEOUT);
    auto latest = chrono::steady_clock::time_point::max() - timeout;
    return (now >= latest) ? chrono::steady_clock::time_point::max() : (now + timeout);
}

void desktop_application::clear_request()
{
    pending = false;
    queued_toggle = false;
    target_visible.reset();
    command_window = 0u;
}

void desktop_application::finish_launch()
{
    if(!process_launch.valid() || (process_launch.wait_for(0ms) != future_status::ready))
    {
        return;
    }

    auto session_map = exchange(launch_session_map, {});

    try
    {
        process = process_launch.get();
    }
    catch(...)
    {
        clear_request();
        throw;
    }

    deadline = get_start_deadline(chrono::steady_clock::now());

    for(const auto &[id, identity] : session_map)
    {
        observe_session(id, identity);
    }
}

shared_ptr<window_surface_t> desktop_application::find_surface(const service_runtime &runtime) const
{
    auto commanded = runtime.get_surface_by_id(command_window);

    if(((commanded && session_set.contains(commanded->session)) && commanded->enabled) && !commanded->auxiliary)
    {
        return commanded;
    }

    for(auto iterator = runtime.window_list.rbegin();iterator != runtime.window_list.rend();iterator++)
    {
        auto surface = runtime.get_surface_by_id(*iterator);

        if(((surface && session_set.contains(surface->session)) && surface->enabled) && !surface->auxiliary)
        {
            return surface;
        }
    }

    return {};
}

bool desktop_application::has_tracking(const service_runtime &runtime, const window_surface_t &surface) const
{
    auto head = runtime.frame_map.find(HEAD_REFERENCE);
    return ((head != runtime.frame_map.end()) && head->second.has_value()) && runtime.get_world_pose(surface).has_value();
}

void desktop_application::send_visibility(service_runtime &runtime, const window_surface_t &surface)
{
    if(*target_visible)
    {
        runtime.publish_tracking(session);
    }

    runtime.send(session, json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(event_type_key_t::window_visibility)}, {get_common_key(common_key_t::window), surface.local_id}, {get_common_key(common_key_t::visible), *target_visible}});
    command_window = surface.id;
    deadline = get_start_deadline(chrono::steady_clock::now());
}

desktop_application::desktop_application(filesystem::path executable, vector<u32string> argument_list, bool run_as_administrator) : executable(move(executable)), argument_list(move(argument_list)), run_as_administrator(run_as_administrator)
{
}

desktop_application::~desktop_application() = default;

void desktop_application::start_hidden()
{
    if(!process || !process->is_alive())
    {
        process = make_unique<process_watch>(executable, argument_list, process_launch_option_t{{}, {}, run_as_administrator, false});
    }
}

void desktop_application::request_toggle()
{
    finish_launch();

    if(!process_launch.valid() && (!process || !process->is_alive()))
    {
        process.reset();
        session = 0u;
        session_set.clear();
        clear_request();

        if(run_as_administrator)
        {
            packaged_task<unique_ptr<process_watch>()> launch([executable = executable, argument_list = argument_list]()
            {
                return make_unique<process_watch>(executable, argument_list, process_launch_option_t{{}, {}, true});
            });

            auto result = launch.get_future();
            thread(move(launch)).detach();
            process_launch = move(result);
        }
        else
        {
            process = make_unique<process_watch>(executable, argument_list);
        }

        target_visible = false;
    }

    if(!pending)
    {
        deadline = get_start_deadline(chrono::steady_clock::now());
    }

    pending = true;
    queued_toggle = !queued_toggle;

    if(!queued_toggle && !target_visible)
    {
        clear_request();
    }
}

void desktop_application::observe_session(uint64_t id, const process_identity_t &identity)
{
    if(process_launch.valid())
    {
        launch_session_map.insert_or_assign(id, identity);
        return;
    }

    if((process && (process->get_pid() == identity.id)) && (process->get_creation_time() == identity.created))
    {
        session_set.insert(id);

        if(session == 0u)
        {
            session = id;
        }
    }
}

void desktop_application::disconnect_session(uint64_t id)
{
    launch_session_map.erase(id);
    session_set.erase(id);

    if(session == id)
    {
        session = 0u;
        command_window = 0u;

        if(pending)
        {
            deadline = get_start_deadline(chrono::steady_clock::now());
        }
    }
}

uint64_t desktop_application::get_session_id() const
{
    return session;
}

void desktop_application::update(service_runtime &runtime)
{
    finish_launch();

    if(!pending)
    {
        if(auto surface = find_surface(runtime))
        {
            session = surface->session;
        }

        return;
    }

    if(process_launch.valid())
    {
        return;
    }

    if(!process || !process->is_alive())
    {
        clear_request();
        process.reset();
        session = 0u;
        session_set.clear();
        fail(error_key_t::desktop_open_failed, convert_u32str_to_str(executable.u32string()));
    }

    auto surface = find_surface(runtime);

    if(!surface)
    {
        if(chrono::steady_clock::now() >= deadline)
        {
            clear_request();
            fail(error_key_t::desktop_open_failed, convert_u32str_to_str(executable.u32string()));
        }

        return;
    }

    session = surface->session;

    if(command_window == 0u)
    {
        deadline = get_start_deadline(chrono::steady_clock::now());
    }

    if((target_visible && (command_window == 0u)) && queued_toggle)
    {
        target_visible = !(*target_visible);
        queued_toggle = false;
    }

    if(target_visible && (surface->visible == (*target_visible)))
    {
        command_window = 0u;

        if((*target_visible) && !queued_toggle)
        {
            if(!has_tracking(runtime, *surface))
            {
                return;
            }

            uint64_t id = surface->id;
            erase(runtime.window_list, id);
            runtime.window_list.push_back(id);
            runtime.select_window(id);
        }

        target_visible.reset();
    }

    if(!target_visible)
    {
        if(!queued_toggle)
        {
            clear_request();
            return;
        }

        target_visible = !surface->visible;
        queued_toggle = false;
    }

    if((command_window != 0u) && (chrono::steady_clock::now() >= deadline))
    {
        clear_request();
        fail(error_key_t::desktop_open_failed, convert_u32str_to_str(executable.u32string()));
    }

    if((command_window == surface->id) || ((*target_visible) && !has_tracking(runtime, *surface)))
    {
        return;
    }

    send_visibility(runtime, *surface);
}