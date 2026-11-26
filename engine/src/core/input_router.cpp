#include "input_router.h"
#include "core/service_runtime.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "serialization/error_encode.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iterator>
#include <string_view>
#include <string>
#include <utility>
#include <vector>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>

using namespace std;

chrono::steady_clock::time_point input_router::get_drain_deadline(chrono::steady_clock::time_point now)
{
    auto timeout = chrono::duration_cast<chrono::steady_clock::duration>(DRAIN_TIMEOUT);
    auto latest = chrono::steady_clock::time_point::max() - timeout;
    return (now >= latest) ? chrono::steady_clock::time_point::max() : (now + timeout);
}

shared_ptr<bool> input_router::get_session_lifetime(uint64_t session) const
{
    auto found = session_lifetime_map.find(session);
    return (found == session_lifetime_map.end()) ? nullptr : found->second;
}

bool input_router::is_session_live(uint64_t session) const
{
    auto found = session_lifetime_map.find(session);
    return ((session != 0u) && (found != session_lifetime_map.end())) && (*found->second);
}

json input_router::create_event(event_type_key_t type) const
{
    return json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::event)}, {get_common_key(common_key_t::event_type), get_event_type_key(type)}};
}

void input_router::send_window_event(const shared_ptr<window_surface_t> &window, json event)
{
    if(window && is_session_live(window->session))
    {
        event[get_common_key(common_key_t::window)] = window->local_id;
        runtime.send(window->session, event);
    }
}

void input_router::publish_state(bool include_provider_list)
{
    if(draining || stopping)
    {
        return;
    }

    for(uint64_t session : runtime.provider.get_session_list())
    {
        if(!is_session_live(session))
        {
            continue;
        }

        json event = create_event(event_type_key_t::input_ui_state);
        bool active = is_active_provider(session);
        event[get_common_key(common_key_t::physical)] = physical;
        event[get_common_key(common_key_t::active)] = active;
        event[get_common_key(common_key_t::rectangle)] = active ? rectangle : json(nullptr);

        if(include_provider_list)
        {
            event[get_common_key(common_key_t::provider_list)] = runtime.provider.get_provider_list();
        }

        runtime.send(session, event);
    }

    if(auto window = runtime.get_surface_by_id(get_current_window_id()))
    {
        json event = create_event(event_type_key_t::input_ui_state);
        event[get_common_key(common_key_t::physical)] = physical;
        event[get_common_key(common_key_t::rectangle)] = rectangle;

        if(!rectangle.is_null())
        {
            event[get_common_key(common_key_t::enable_virtual_keyboard)] = enable_virtual_keyboard;
            event[get_common_key(common_key_t::enable_ime)] = enable_ime;
        }

        if(include_provider_list)
        {
            event[get_common_key(common_key_t::provider_list)] = runtime.provider.get_provider_list(window->session);
        }

        send_window_event(window, move(event));
    }
}

bool input_router::has_required_provider(uint64_t session, bool virtual_keyboard, bool ime) const
{
    return (!ime || is_session_live(runtime.provider.get_selected_ime_session(session))) && ((physical || !virtual_keyboard) || is_session_live(runtime.provider.get_active_session(provider_role_key_t::layout)));
}

void input_router::refresh_route()
{
    bool active = (get_current_window_id() != 0u) && !rectangle.is_null();
    auto owner = runtime.get_surface_by_id(get_current_window_id());
    ime_session = ((active && enable_ime) && owner) ? runtime.provider.get_selected_ime_session(owner->session) : 0u;
    layout_session = (((active && !physical) && enable_virtual_keyboard) && (!enable_ime || is_session_live(ime_session))) ? runtime.provider.get_active_session(provider_role_key_t::layout) : 0u;
}

void input_router::process_queue()
{
    if(((processing || draining) || finishing) || stopping)
    {
        return;
    }

    processing = true;

    try
    {
        while(!draining)
        {
            task_t task;

            if(!system_queue.empty())
            {
                task = move(system_queue.front());
                system_queue.pop_front();
            }
            else
            {
                if(task_queue.empty())
                {
                    break;
                }

                auto position = task_queue.begin();
                bool needs_ime = (physical && enable_ime) && !rectangle.is_null();
                auto owner = runtime.get_surface_by_id(get_current_window_id());
                bool ready = !owner || is_session_live(runtime.provider.get_selected_ime_session(owner->session));

                if((needs_ime && !ready) && (position->type == task_type_t::input))
                {
                    if(recovery_queue.empty())
                    {
                        break;
                    }

                    position = recovery_queue.front();
                }

                if(position->type == task_type_t::recovery)
                {
                    recovery_queue.pop_front();
                }

                task = move(*position);
                task_queue.erase(position);
            }

            task_session = task.session;

            if(!task.lifetime || (*task.lifetime))
            {
                task.action();
            }
        }
    }
    catch(...)
    {
        task_session = 0u;
        processing = false;
        throw;
    }

    task_session = 0u;
    processing = false;
}

void input_router::enqueue(uint64_t session, function<void()> action, task_type_t type, bool boundary)
{
    if(stopping)
    {
        return;
    }

    auto lifetime = (session == 0u) ? nullptr : get_session_lifetime(session);

    if((session != 0u) && (!lifetime || !(*lifetime)))
    {
        return;
    }

    task_t task{session, move(action), type, move(lifetime)};

    if(type == task_type_t::system)
    {
        system_queue.push_back(move(task));
    }
    else
    {
        task_queue.push_back(move(task));

        if(type == task_type_t::recovery)
        {
            recovery_queue.push_back(prev(task_queue.end()));
        }
    }

    if(boundary)
    {
        motion_cache.clear();
    }

    process_queue();
}

void input_router::finish_transition()
{
    waiting_session = 0u;
    draining = false;
    ime_shortcut_pending.reset();
    ime_shortcut_cancelled = false;
    layout_alt_down = false;
    layout_alt_candidate = false;
    old_layout = 0u;
    old_ime = 0u;
    old_window.reset();
    auto action = move(completion);
    finishing = true;

    try
    {
        if(action && !stopping)
        {
            action();
        }
    }
    catch(...)
    {
        finishing = false;
        state_response = {};
        throw;
    }

    finishing = false;
    refresh_route();
    publish_state(true);

    if(auto respond = exchange(state_response, {}))
    {
        respond();
    }

    process_queue();
}

void input_router::advance_drain()
{
    waiting_session = 0u;

    if(draining_layout)
    {
        draining_layout = false;

        if((old_ime != 0u) && is_session_live(old_ime))
        {
            waiting_session = old_ime;
        }
    }

    if(waiting_session != 0u)
    {
        deadline = get_drain_deadline(chrono::steady_clock::now());
        runtime.send(waiting_session, create_event(event_type_key_t::input_drain));
        return;
    }

    finish_transition();
}

void input_router::begin_transition(function<void()> action)
{
    REQUIRE(!draining, error_key_t::control_focus_failed);
    draining = true;
    completion = move(action);
    motion_cache.clear();
    ime_shortcut_pending.reset();
    layout_alt_candidate = false;
    old_window = runtime.get_surface_by_id(current_window);
    old_window_valid = selection_valid;
    old_layout = layout_session;
    old_ime = ime_session;

    for(const auto &[key, event] : pressed_key_map)
    {
        json release = event;
        release[get_common_key(common_key_t::event_type)] = get_event_type_key(event_type_key_t::key_up);
        release.erase(get_common_key(common_key_t::text));

        if(key == U"Alt")
        {
            release[get_common_key(common_key_t::alt)] = false;
        }
        else if(key == U"Shift")
        {
            release[get_common_key(common_key_t::shift)] = false;
        }
        else if(key == U"Ctrl")
        {
            release[get_common_key(common_key_t::ctrl)] = false;
        }
        else if(key == U"Meta")
        {
            release[get_common_key(common_key_t::meta)] = false;
        }

        if((old_ime != 0u) && is_session_live(old_ime))
        {
            runtime.send(old_ime, release);
        }
        else if((old_ime == 0u) && ((old_window_valid && old_window) && (get_current_window_id() != 0u)))
        {
            send_window_event(old_window, move(release));
        }

        suppressed_key_set.insert(key);
    }

    pressed_key_map.clear();
    draining_layout = true;

    if((old_layout != 0u) && is_session_live(old_layout))
    {
        waiting_session = old_layout;
        deadline = get_drain_deadline(chrono::steady_clock::now());
        runtime.send(waiting_session, create_event(event_type_key_t::input_drain));
    }
    else
    {
        advance_drain();
    }
}

void input_router::change_window(uint64_t id)
{
    auto old = runtime.get_surface_by_id(current_window);
    runtime.release_screen_keyboard(current_window);

    if(old)
    {
        json state = create_event(event_type_key_t::input_ui_state);
        state[get_common_key(common_key_t::physical)] = physical;
        state[get_common_key(common_key_t::rectangle)] = nullptr;
        send_window_event(old, move(state));
        send_window_event(old, create_event(event_type_key_t::focus_out));
    }

    current_window = id;
    selection_valid = true;
    rectangle = nullptr;
    auto next = runtime.get_surface_by_id(get_current_window_id());
    runtime.provider.set_selection_owner(next ? next->session : 0u);

    if(next)
    {
        if(!disabled_window_list.empty())
        {
            auto previous = runtime.get_surface_by_id(disabled_window_list.back());

            if(!previous || (previous->session != next->session))
            {
                disabled_window_list.clear();
            }
        }

        erase(disabled_window_list, id);
        send_window_event(next, create_event(event_type_key_t::focus_in));
    }
    else
    {
        current_window = 0u;
    }
}

void input_router::finish_window_selection(uint64_t id)
{
    auto found = pending_selection_count_map.find(id);

    if(found != pending_selection_count_map.end())
    {
        found->second--;

        if(found->second == 0u)
        {
            pending_selection_count_map.erase(found);
        }
    }
}

void input_router::restore_window()
{
    erase_if(disabled_window_list, [this](uint64_t id)
    {
        auto target = runtime.get_surface_by_id(id);
        return ((!target || !target->visible) || target->auxiliary) || !is_session_live(target->session);
    });

    if(((stopping || processing) || (draining || finishing)) || invalidation_pending)
    {
        return;
    }

    if((disabled_window_list.empty() || !pending_selection_count_map.empty()) || (get_current_window_id() != 0u))
    {
        return;
    }

    auto previous = runtime.get_surface_by_id(disabled_window_list.back());
    uint64_t next = 0u;

    for(auto iterator = disabled_window_list.rbegin();iterator != disabled_window_list.rend();iterator++)
    {
        auto target = runtime.get_surface_by_id(*iterator);

        if((target->session == previous->session) && (target->enabled && runtime.get_world_pose(*target)))
        {
            next = target->id;
            break;
        }
    }

    if((next == 0u) && !previous->enabled)
    {
        for(uint64_t id : runtime.window_list)
        {
            auto target = runtime.get_surface_by_id(id);

            if((((((target->session == previous->session) && target->visible) && target->enabled) && !target->auxiliary) && is_session_live(target->session)) && runtime.get_world_pose(*target))
            {
                if(next != 0u)
                {
                    return;
                }

                next = id;
            }
        }
    }

    if(next != 0u)
    {
        begin_transition([this, next]()
        {
            change_window(next);
        });
    }
}

bool input_router::is_ime_shortcut_modifier(keyboard_key_t key)
{
    return (((key == keyboard_key_t::control) || ((key == keyboard_key_t::left_control) || (key == keyboard_key_t::right_control))) || ((key == keyboard_key_t::shift) || ((key == keyboard_key_t::left_shift) || (key == keyboard_key_t::right_shift)))) || ((key == keyboard_key_t::alt) || ((key == keyboard_key_t::left_alt) || (key == keyboard_key_t::right_alt)));
}

optional<input_router::shortcut_type_t> input_router::process_ime_shortcut(json &event, event_type_key_t type)
{
    keyboard_key_t key = parse_keyboard_key(event.at(get_common_key(common_key_t::key)).get_ref<const string &>());
    bool modifier = is_ime_shortcut_modifier(key);
    bool down = type == event_type_key_t::key_down;
    bool ctrl = event.value(get_common_key(common_key_t::ctrl), false);
    bool alt = event.value(get_common_key(common_key_t::alt), false);
    bool shift = event.value(get_common_key(common_key_t::shift), false);
    bool meta = event.value(get_common_key(common_key_t::meta), false);
    bool blocked = meta || (ctrl && alt);
    bool alt_key = (key == keyboard_key_t::alt) || ((key == keyboard_key_t::left_alt) || (key == keyboard_key_t::right_alt));

    if((down && alt_key) && !layout_alt_down)
    {
        layout_alt_down = true;
        layout_alt_candidate = (!draining && !shift) && (!ctrl && !meta);
    }
    else if(down && !alt_key)
    {
        layout_alt_candidate = false;
    }
    else if(!down && alt_key)
    {
        event[get_common_key(common_key_t::alt_tap)] = (layout_alt_candidate && !draining) && ((!alt && !shift) && (!ctrl && !meta));
        layout_alt_down = alt;
        layout_alt_candidate = false;
    }

    if(down)
    {
        if(!modifier || blocked)
        {
            ime_shortcut_pending.reset();
            ime_shortcut_cancelled = true;
        }
        else if(!ime_shortcut_cancelled && (shift && (ctrl != alt)))
        {
            ime_shortcut_pending = ctrl ? shortcut_type_t::ime : shortcut_type_t::language;
        }

        return nullopt;
    }

    optional<shortcut_type_t> requested;

    if((modifier && ime_shortcut_pending.has_value()) && (!blocked && !ime_shortcut_cancelled))
    {
        bool shift_key = (key == keyboard_key_t::shift) || ((key == keyboard_key_t::left_shift) || (key == keyboard_key_t::right_shift));
        bool ctrl_key = (key == keyboard_key_t::control) || ((key == keyboard_key_t::left_control) || (key == keyboard_key_t::right_control));

        if(shift_key || (((*ime_shortcut_pending) == shortcut_type_t::ime) ? ctrl_key : alt_key))
        {
            requested = ime_shortcut_pending;
            ime_shortcut_pending.reset();
            ime_shortcut_cancelled = true;
        }
    }

    if((!ctrl && !alt) && !shift)
    {
        ime_shortcut_pending.reset();
        ime_shortcut_cancelled = false;
    }

    return requested;
}

void input_router::route_key(json event)
{
    auto target = runtime.get_surface_by_id(get_current_window_id());

    if(!target || !physical)
    {
        return;
    }

    if(ime_session != 0u)
    {
        if(is_session_live(ime_session))
        {
            runtime.send(ime_session, event);
        }
    }
    else
    {
        send_window_event(target, move(event));
    }
}

void input_router::send_failure(const function<void(const json &)> &respond, const exception &error, const source_location &location) const
{
    respond(json{{"ok", false}, {"error", encode_error_payload(error, location)}});
}

input_router::input_router(service_runtime &runtime) : runtime(runtime)
{
}

uint64_t input_router::get_current_window_id() const
{
    auto target = runtime.get_surface_by_id(current_window);

    if((!selection_valid || !target) || ((!target->visible || !target->enabled) || target->auxiliary))
    {
        return 0u;
    }

    return runtime.get_world_pose(*target) ? current_window : 0u;
}

bool input_router::is_physical_mode() const
{
    return physical;
}

bool input_router::has_input_area(uint64_t session) const
{
    if(rectangle.is_null())
    {
        return false;
    }

    auto window = runtime.get_surface_by_id(current_window);
    return (window && (window->session == session)) || (old_window && (old_window->session == session));
}

bool input_router::is_active_provider(uint64_t session) const
{
    return ((is_session_live(session) && ((session == ime_session) || (session == layout_session))) && (get_current_window_id() != 0u)) && !rectangle.is_null();
}

bool input_router::is_input_ui_surface_active(const window_surface_t &surface) const
{
    if(!surface.auxiliary || !is_session_live(surface.session))
    {
        return false;
    }

    if(is_active_provider(surface.session))
    {
        return true;
    }

    auto owner = runtime.get_surface_by_id(get_current_window_id());
    return (((!rectangle.is_null() && enable_ime) && owner) && (owner->session == surface.session)) && !runtime.provider.get_role(surface.session);
}

optional<pose_t> input_router::get_reference_pose(const window_surface_t &surface) const
{
    if(!is_input_ui_surface_active(surface))
    {
        return nullopt;
    }

    auto window = runtime.get_surface_by_id(current_window);

    if(!window || window->auxiliary)
    {
        return nullopt;
    }

    unordered_map<uint64_t, optional<pose_t>> cache;
    auto anchor = runtime.resolve_pose(*window, cache);

    if(!anchor)
    {
        return nullopt;
    }

    auto role = runtime.provider.get_role(surface.session);
    bool at_window_corner = physical && !role.has_value();
    double scale = window->physical_scale / service_runtime::LOGICAL_PIXELS_PER_METER;
    double column = at_window_corner ? static_cast<double>(window->width) : (rectangle.at(get_common_key(common_key_t::left)).get<double>() + (rectangle.at(get_common_key(common_key_t::width)).get<double>() * 0.5));
    double bottom = at_window_corner ? static_cast<double>(window->height) : (rectangle.at(get_common_key(common_key_t::top)).get<double>() + rectangle.at(get_common_key(common_key_t::height)).get<double>());
    double top = bottom * scale;

    for(uint64_t id : runtime.window_list)
    {
        const auto &candidate = *runtime.get_surface_by_id(id);
        auto candidate_role = runtime.provider.get_role(candidate.session);
        bool preceding = (candidate.session == surface.session) && (candidate.id < surface.id);
        bool ime_before_layout = (role == provider_role_key_t::layout) && (candidate_role == provider_role_key_t::ime);
        bool application_before_provider = (!physical && role.has_value()) && !candidate_role;

        if(((candidate.auxiliary && candidate.visible) && is_input_ui_surface_active(candidate)) && ((preceding || ime_before_layout) || application_before_provider))
        {
            top += (static_cast<double>(candidate.height) / static_cast<double>(candidate.width)) * runtime.get_physical_width(candidate);
        }
    }

    vec3_t position{column * scale, -top, 0.0};
    quat_t rotation;

    if(physical && (window->curvature != 0.0))
    {
        double owner_width = runtime.get_physical_width(*window);
        auto attachment = runtime.get_surface_local_point(*window, owner_width, column, bottom);
        double half_angle = ((column * scale) - (owner_width * 0.5)) * (window->curvature * -0.5);
        // The surface point is centered on the overlay. The reference pose starts at its top left.
        position.x = attachment.x + (owner_width * 0.5);
        position.z = attachment.z;
        rotation = quat_t{0.0, sin(half_angle), 0.0, cos(half_angle)};
    }

    double depth = at_window_corner ? 0.0 : INPUT_UI_DEPTH_OFFSET;
    auto head = runtime.frame_map.find(service_runtime::HEAD_REFERENCE);

    if((head != runtime.frame_map.end()) && head->second)
    {
        if(anchor->get_inverse().transform_point(head->second->position).z < 0.0)
        {
            depth = -depth;
        }
    }

    double width = runtime.get_physical_width(surface);
    double offset = at_window_corner ? -width : (width * -0.5);
    pose_t reference = (*anchor) * pose_t{position + rotation.rotate(vec3_t{offset, 0.0, depth}), rotation};
    return reference.is_finite() ? optional<pose_t>{reference} : nullopt;
}

bool input_router::handle_request(uint64_t session, const json &request, const function<void(const json &)> &respond, process_identity_t process)
{
    auto operation = parse_operation_key(request.at(get_request_key(request_key_t::op)).get_ref<const string &>());
    return handle_operation(session, request, respond, process, operation);
}

bool input_router::handle_operation(uint64_t session, const json &request, const function<void(const json &)> &respond, process_identity_t process, optional<operation_key_t> operation)
{
    if(!session_lifetime_map.contains(session))
    {
        session_lifetime_map.emplace(session, make_shared<bool>(true));
    }

    runtime.provider.observe_session(session);

    if(operation == operation_key_t::input_provider_drained)
    {
        try
        {
            REQUIRE((draining && (waiting_session == session)) && (chrono::steady_clock::now() < deadline), error_key_t::control_focus_failed);
            advance_drain();
            respond(json{{"ok", true}, {"value", nullptr}});
        }
        catch(const exception &error)
        {
            send_failure(respond, error);
        }

        return true;
    }

    if(operation == operation_key_t::input_provider_register)
    {
        if(runtime.provider.is_registration_waiting_for_launch(process))
        {
            REQUIRE(!registration_map.contains(session), error_key_t::invalid_session);

            registration_map.emplace(session, make_pair(process, [this, session, request, respond, process]()
            {
                runtime.execute(session, request, respond, process);
            }));

            return true;
        }

        return false;
    }

    bool management = (operation == operation_key_t::input_provider_start) || (operation == operation_key_t::input_provider_select);

    if((!management && (operation != operation_key_t::show_input_ui)) && (operation != operation_key_t::hide_input_ui))
    {
        return false;
    }

    enqueue(session, [this, session, request, respond, operation, management, process]()
    {
        try
        {
            if(management)
            {
                auto value = runtime.dispatch(session, request, process, operation);
                respond(json{{get_response_key(response_key_t::ok), true}, {get_response_key(response_key_t::value), move(value)}});
                return;
            }

            if(operation == operation_key_t::show_input_ui)
            {
                REQUIRE(!runtime.provider.get_role(session), error_key_t::invalid_input_provider_role);
                uint64_t id = runtime.find_surface(session, read_unsigned(request.at(get_common_key(common_key_t::window)), get_common_key(common_key_t::window)));
                REQUIRE(id == get_current_window_id(), error_key_t::control_focus_failed);
                const json &value = request.at(get_common_key(common_key_t::rectangle));
                REQUIRE(value.is_object(), error_key_t::object_required, string(get_common_key(common_key_t::rectangle)));
                json next = json::object();

                for(string_view name : {get_common_key(common_key_t::left), get_common_key(common_key_t::top), get_common_key(common_key_t::width), get_common_key(common_key_t::height)})
                {
                    next[name] = read_number(value.at(name), name);
                }

                REQUIRE((next.at(get_common_key(common_key_t::width)).get<double>() > 0.0) && (next.at(get_common_key(common_key_t::height)).get<double>() > 0.0), error_key_t::positive_rect_required);
                auto layout_key = get_common_key(common_key_t::enable_virtual_keyboard);
                auto ime_key = get_common_key(common_key_t::enable_ime);
                REQUIRE(!request.contains(layout_key) || request.at(layout_key).is_boolean(), error_key_t::control_focus_failed);
                REQUIRE(!request.contains(ime_key) || request.at(ime_key).is_boolean(), error_key_t::control_focus_failed);
                bool virtual_keyboard = request.value(layout_key, true);
                bool ime = request.value(ime_key, true);
                REQUIRE(has_required_provider(session, virtual_keyboard, ime), error_key_t::control_focus_failed);

                auto apply = [this, session, id, next, virtual_keyboard, ime, respond]()
                {
                    if(!is_session_live(session))
                    {
                        return;
                    }

                    try
                    {
                        REQUIRE(get_current_window_id() == id, error_key_t::control_focus_failed);
                        REQUIRE(has_required_provider(session, virtual_keyboard, ime), error_key_t::control_focus_failed);
                        rectangle = next;
                        enable_virtual_keyboard = virtual_keyboard;
                        enable_ime = ime;

                        if(finishing)
                        {
                            state_response = [respond]()
                            {
                                respond(json{{"ok", true}, {"value", nullptr}});
                            };
                        }
                        else
                        {
                            refresh_route();
                            publish_state(true);
                            respond(json{{"ok", true}, {"value", nullptr}});
                        }
                    }
                    catch(const exception &error)
                    {
                        send_failure(respond, error);
                    }
                };

                if(rectangle.is_null() || ((enable_virtual_keyboard != virtual_keyboard) || (enable_ime != ime)))
                {
                    begin_transition(move(apply));
                }
                else
                {
                    apply();
                }
            }
            else
            {
                auto window = runtime.get_surface_by_id(current_window);

                if(rectangle.is_null())
                {
                    respond(json{{"ok", true}, {"value", nullptr}});
                    return;
                }

                REQUIRE((window && (window->session == session)) || is_active_provider(session), error_key_t::control_focus_failed);

                begin_transition([this, session, respond]()
                {
                    rectangle = nullptr;

                    state_response = [this, session, respond]()
                    {
                        if(is_session_live(session))
                        {
                            respond(json{{"ok", true}, {"value", nullptr}});
                        }
                    };
                });
            }
        }
        catch(const exception &error)
        {
            send_failure(respond, error);
        }
    },
    management ? task_type_t::recovery : task_type_t::control);
    return true;
}

void input_router::forward_provider_event(uint64_t session, const json &event)
{
    REQUIRE(event.is_object(), error_key_t::object_required);
    REQUIRE(event.at(get_common_key(common_key_t::event_type)).is_string(), error_key_t::unknown_protocol_operation);
    auto type = parse_event_type_key(event.at(get_common_key(common_key_t::event_type)).get_ref<const string &>());
    bool layout = draining ? ((session == old_layout) && draining_layout) : (session == layout_session);
    bool ime = draining ? (session == old_ime) : (session == ime_session);
    REQUIRE((session != 0u) && (layout || ime), error_key_t::control_focus_failed);
    REQUIRE(is_session_live(session), error_key_t::invalid_session);
    REQUIRE(((type == event_type_key_t::key_down) || (type == event_type_key_t::key_up)) || ((type == event_type_key_t::ime_submit) && ime), error_key_t::unknown_protocol_operation);
    json message = event;
    message[get_common_key(common_key_t::message_type)] = get_message_type_key(message_type_key_t::event);
    message.erase(get_common_key(common_key_t::session_id));
    message.erase(get_common_key(common_key_t::session_token));
    message.erase(get_common_key(common_key_t::window));

    if(type == event_type_key_t::ime_submit)
    {
        REQUIRE(message.at(get_common_key(common_key_t::text)).is_string(), error_key_t::control_focus_failed);
        convert_str_to_u32str(message.at(get_common_key(common_key_t::text)).get_ref<const string &>());
    }
    else
    {
        REQUIRE(message.at(get_common_key(common_key_t::key)).is_string(), error_key_t::control_focus_failed);
        convert_str_to_u32str(message.at(get_common_key(common_key_t::key)).get_ref<const string &>());

        if(message.contains(get_common_key(common_key_t::text)))
        {
            REQUIRE(message.at(get_common_key(common_key_t::text)).is_string(), error_key_t::control_focus_failed);
            convert_str_to_u32str(message.at(get_common_key(common_key_t::text)).get_ref<const string &>());
        }

        for(string_view name : {get_common_key(common_key_t::shift), get_common_key(common_key_t::ctrl), get_common_key(common_key_t::alt), get_common_key(common_key_t::meta), get_common_key(common_key_t::alt_tap)})
        {
            REQUIRE(!message.contains(name) || message.at(name).is_boolean(), error_key_t::control_focus_failed);
        }
    }

    auto window = draining ? old_window : runtime.get_surface_by_id(get_current_window_id());
    REQUIRE(draining || (window && !rectangle.is_null()), error_key_t::control_focus_failed);
    uint64_t target = draining ? old_ime : ime_session;

    if(layout)
    {
        REQUIRE(draining || !physical, error_key_t::control_focus_failed);
        REQUIRE(!enable_ime || ((target != 0u) && is_session_live(target)), error_key_t::control_focus_failed);
        auto switch_requested = process_ime_shortcut(message, *type);

        if((target != 0u) && is_session_live(target))
        {
            runtime.send(target, message);
        }

        if(!draining && ((target != 0u) && switch_requested))
        {
            if((*switch_requested) == shortcut_type_t::language)
            {
                switch_language();
            }
            else
            {
                switch_ime();
            }
        }
    }

    if((!layout || (target == 0u)) && window)
    {
        auto live = runtime.get_surface_by_id(window->id);

        if((((((!draining || old_window_valid) && live) && live->visible) && live->enabled) && !live->auxiliary) && runtime.get_world_pose(*live))
        {
            send_window_event(live, move(message));
        }
    }
}

bool input_router::prepare_activation(provider_role_key_t role, uint64_t previous, uint64_t next)
{
    if((next != 0u) && !is_session_live(next))
    {
        return false;
    }

    bool enabled = (role == provider_role_key_t::ime) ? enable_ime : (!physical && enable_virtual_keyboard);

    if((((stopping || (next == 0u)) || (previous == next)) || rectangle.is_null()) || !enabled)
    {
        return true;
    }

    auto lifetime = (task_session == 0u) ? nullptr : get_session_lifetime(task_session);

    auto action = [this, role, next, lifetime]()
    {
        if(!is_session_live(next) || (lifetime && !(*lifetime)))
        {
            runtime.provider.cancel_activation(role, next);
            return;
        }

        begin_transition([this, role, next, lifetime]()
        {
            if(is_session_live(next) && (!lifetime || (*lifetime)))
            {
                runtime.provider.activate_session(role, next);
            }
            else
            {
                runtime.provider.cancel_activation(role, next);
            }
        });
    };

    if((processing && !draining) && !finishing)
    {
        action();
    }
    else
    {
        enqueue(task_session, move(action), task_type_t::system);
    }

    return false;
}

void input_router::handle_provider_changed()
{
    if((stopping || finishing) || draining)
    {
        return;
    }

    auto owner = runtime.get_surface_by_id(get_current_window_id());
    uint64_t selected_ime = (enable_ime && owner) ? runtime.provider.get_selected_ime_session(owner->session) : 0u;
    uint64_t selected_layout = ((!physical && enable_virtual_keyboard) && (!enable_ime || is_session_live(selected_ime))) ? runtime.provider.get_active_session(provider_role_key_t::layout) : 0u;

    if(!rectangle.is_null() && ((ime_session != selected_ime) || (layout_session != selected_layout)))
    {
        enqueue(0u, [this]()
        {
            begin_transition([]()
            {
            });
        },
        task_type_t::system);
    }
    else
    {
        refresh_route();
        publish_state(true);
    }
}

void input_router::select_window(uint64_t id)
{
    auto [found, inserted] = pointer_lifetime_map.try_emplace(id);

    if(inserted)
    {
        found->second = make_shared<bool>(true);
    }

    auto lifetime = found->second;
    pending_selection_count_map[id]++;

    enqueue(0u, [this, id, lifetime]()
    {
        auto target = runtime.get_surface_by_id(id);

        if(((!(*lifetime) || !target) || target->auxiliary) || (id == get_current_window_id()))
        {
            finish_window_selection(id);
            return;
        }

        begin_transition([this, id, lifetime]()
        {
            if(*lifetime)
            {
                change_window(id);
            }

            finish_window_selection(id);
        });
    });
}

void input_router::invalidate_window(uint64_t id)
{
    auto target = runtime.get_surface_by_id(id);

    if(((!target || !target->visible) || target->auxiliary) || !is_session_live(target->session))
    {
        erase(disabled_window_list, id);
    }
    else if(((current_window == id) && selection_valid) && !target->enabled)
    {
        erase(disabled_window_list, id);
        disabled_window_list.push_back(id);
    }

    if(pending_selection_count_map.contains(id))
    {
        cancel_pointer(id);
    }

    if(current_window != id)
    {
        return;
    }

    selection_valid = false;
    runtime.release_screen_keyboard(id);

    if(old_window && (old_window->id == id))
    {
        old_window_valid = false;
    }

    if(invalidation_pending)
    {
        return;
    }

    invalidation_pending = true;

    enqueue(0u, [this, id]()
    {
        invalidation_pending = false;

        if(current_window == id)
        {
            begin_transition([this, id]()
            {
                if(current_window == id)
                {
                    change_window(0u);
                }
            });
        }
    },
    task_type_t::system);
}

void input_router::cancel_pointer(uint64_t id)
{
    if(auto found = pointer_lifetime_map.find(id); found != pointer_lifetime_map.end())
    {
        *found->second = false;
        pointer_lifetime_map.erase(found);
    }

    motion_cache.clear();
}

void input_router::deliver_pointer(uint64_t id, const json &event)
{
    auto target = runtime.get_surface_by_id(id);

    if(!target)
    {
        return;
    }

    u32string hand = convert_str_to_u32str(event.at(get_common_key(common_key_t::hand)).get<string>());
    bool lost = event.value(get_common_key(common_key_t::lost), false);
    pointer_state_t state{id, get_controller_button_state(event)};
    auto previous = pointer_state_map.find(hand);
    bool movement = ((!lost && (event.value("scroll", int32_t{}) == 0)) && (previous != pointer_state_map.end())) && (previous->second == state);

    if(movement)
    {
        auto found = motion_cache.find(hand);

        if(found != motion_cache.end())
        {
            if(auto value = found->second.lock())
            {
                *value = event;
                return;
            }
        }
    }

    pointer_state_map.insert_or_assign(hand, state);
    auto [found, inserted] = pointer_lifetime_map.try_emplace(id);

    if(inserted)
    {
        found->second = make_shared<bool>(true);
    }

    auto pointer_lifetime = found->second;
    auto value = make_shared<json>(event);

    enqueue(target->session, [this, id, value, pointer_lifetime]()
    {
        auto surface = runtime.get_surface_by_id(id);

        if(((*pointer_lifetime) && surface) && (value->value(get_common_key(common_key_t::lost), false) || ((surface->visible && surface->enabled) && (!surface->auxiliary || is_input_ui_surface_active(*surface)))))
        {
            send_window_event(surface, *value);
        }
    },
    task_type_t::control, !movement);

    if(movement)
    {
        motion_cache.insert_or_assign(hand, value);
    }

    if(lost)
    {
        pointer_state_map.erase(hand);
    }
}

void input_router::set_physical_mode(bool enabled)
{
    enqueue(0u, [this, enabled]()
    {
        if(physical != enabled)
        {
            begin_transition([this, enabled]()
            {
                physical = enabled;
            });
        }
    });
}

void input_router::switch_ime()
{
    enqueue(0u, [this]()
    {
        if((get_current_window_id() != 0u) && (rectangle.is_null() || enable_ime))
        {
            runtime.provider.select_next_provider(provider_role_key_t::ime);
        }
    },
    task_type_t::recovery);
}

void input_router::switch_language()
{
    enqueue(0u, [this]()
    {
        if((get_current_window_id() != 0u) && (rectangle.is_null() || enable_ime))
        {
            runtime.provider.select_next_language();
        }
    },
    task_type_t::recovery);
}

void input_router::release_key_state(const u32string &key)
{
    suppressed_key_set.erase(key);
    pressed_key_map.erase(key);
}

void input_router::reset_keyboard_state()
{
    enqueue(0u, [this]()
    {
        if(pressed_key_map.empty())
        {
            suppressed_key_set.clear();
            return;
        }

        begin_transition([this]()
        {
            suppressed_key_set.clear();
        });
    },
    task_type_t::recovery);
}

void input_router::handle_key(const u32string &key, bool down, bool shift, bool ctrl, const u32string &text, bool alt, bool meta, bool alt_tap)
{
    json event = create_event(down ? event_type_key_t::key_down : event_type_key_t::key_up);
    event[get_common_key(common_key_t::key)] = convert_u32str_to_str(key);
    event[get_common_key(common_key_t::shift)] = shift;
    event[get_common_key(common_key_t::ctrl)] = ctrl;
    event[get_common_key(common_key_t::alt)] = alt;
    event[get_common_key(common_key_t::meta)] = meta;

    if(alt_tap)
    {
        event[get_common_key(common_key_t::alt_tap)] = true;
    }

    if(down && !text.empty())
    {
        event[get_common_key(common_key_t::text)] = convert_u32str_to_str(text);
    }

    enqueue(0u, [this, key, down, event]()
    {
        if(suppressed_key_set.contains(key))
        {
            if(!down)
            {
                suppressed_key_set.erase(key);
            }

            return;
        }

        if(down)
        {
            pressed_key_map.insert_or_assign(key, event);
        }
        else if(pressed_key_map.erase(key) == 0u)
        {
            return;
        }

        route_key(event);
    },
    task_type_t::input);
}

void input_router::update(chrono::steady_clock::time_point now)
{
    for(auto iterator = registration_map.begin();iterator != registration_map.end();)
    {
        if(runtime.provider.is_registration_waiting_for_launch(iterator->second.first))
        {
            iterator++;
            continue;
        }

        auto action = move(iterator->second.second);
        iterator = registration_map.erase(iterator);
        action();
    }

    for(const auto &[id, count] : pending_selection_count_map)
    {
        auto target = runtime.get_surface_by_id(id);

        if((((!target || !target->visible) || !target->enabled) || target->auxiliary) || !runtime.get_world_pose(*target))
        {
            cancel_pointer(id);
        }
    }

    if((draining && (waiting_session != 0u)) && (now >= deadline))
    {
        uint64_t expired = waiting_session;

        if(auto found = session_lifetime_map.find(expired); found != session_lifetime_map.end())
        {
            *found->second = false;
            session_lifetime_map.erase(found);
        }

        if(runtime.provider.close_session)
        {
            runtime.provider.close_session(expired);
        }

        runtime.provider.disconnect(expired);

        if(draining && (waiting_session == expired))
        {
            advance_drain();
        }
    }

    if((current_window != 0u) && (get_current_window_id() == 0u))
    {
        invalidate_window(current_window);
    }

    process_queue();
    restore_window();
}

void input_router::disconnect(uint64_t session)
{
    registration_map.erase(session);

    if(auto found = session_lifetime_map.find(session); found != session_lifetime_map.end())
    {
        *found->second = false;
        session_lifetime_map.erase(found);
    }

    erase_if(disabled_window_list, [this, session](uint64_t id)
    {
        auto target = runtime.get_surface_by_id(id);
        return !target || (target->session == session);
    });

    runtime.provider.cancel_selection(session);

    erase_if(task_queue, [session](const task_t &task)
    {
        return task.session == session;
    });

    erase_if(system_queue, [session](const task_t &task)
    {
        return task.session == session;
    });

    recovery_queue.clear();

    for(auto iterator = task_queue.begin();iterator != task_queue.end();iterator++)
    {
        if(iterator->type == task_type_t::recovery)
        {
            recovery_queue.push_back(iterator);
        }
    }

    motion_cache.clear();

    if(auto target = runtime.get_surface_by_id(current_window); target && (target->session == session))
    {
        invalidate_window(current_window);
    }

    runtime.provider.disconnect(session);

    if(draining && (waiting_session == session))
    {
        advance_drain();
    }
}

void input_router::shutdown()
{
    stopping = true;
    task_queue.clear();
    recovery_queue.clear();
    system_queue.clear();
    registration_map.clear();
    session_lifetime_map.clear();
    motion_cache.clear();
    pointer_state_map.clear();
    pointer_lifetime_map.clear();
    pending_selection_count_map.clear();
    disabled_window_list.clear();
    completion = {};
    waiting_session = 0u;
    draining = false;
    current_window = 0u;
    rectangle = nullptr;
    pressed_key_map.clear();
    suppressed_key_set.clear();
}