#include "engine_host.h"
#include "common/error.h"
#include "common/protocol_key.h"
#include "core/input_provider_manager.h"
#include "core/engine_configuration.h"
#include "core/desktop_application.h"
#include "core/service_runtime.h"
#include "driver/ipc/ipc_server.h"
#include "driver/steamvr/openvr_runtime.h"
#include "driver/steamvr/overlay_manager.h"
#include "driver/steamvr/steamvr_input.h"
#include "driver/process/application_environment.h"
#include "driver/process/process_watch.h"
#include "driver/ipc/bootstrap_server.h"
#include "driver/clipboard/clipboard.h"
#include "driver/graphics/graphics_renderer.h"
#include "driver/keyboard/keyboard_broker.h"
#include "driver/process/stop_signal.h"
#include "localization/error_language.h"
#include <json.hpp>
#include <chrono>
#include <cstdint>
#include <system_error>
#include <vector>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

using namespace std;

process_identity_t engine_host::launch_input_provider(const input_provider_configuration_t &definition)
{
    auto process = make_unique<process_watch>(definition.executable, definition.argument_list);
    process_identity_t identity{process->get_pid(), process->get_creation_time()};
    provider_process_map.insert_or_assign(identity.id, move(process));
    return identity;
}

void engine_host::stop_input_provider(const process_identity_t &process) noexcept
{
    auto found = provider_process_map.find(process.id);

    if((found != provider_process_map.end()) && (found->second->get_creation_time() == process.created))
    {
        provider_process_map.erase(found);
    }
}

bool engine_host::is_input_provider_alive(const process_identity_t &process) const
{
    auto found = provider_process_map.find(process.id);

    if(found != provider_process_map.end())
    {
        return (found->second->get_creation_time() == process.created) && found->second->is_alive();
    }

    try
    {
        process_watch candidate(process.id);
        return (candidate.get_creation_time() == process.created) && candidate.is_alive();
    }
    catch(const exception &)
    {
        return false;
    }
}

bool engine_host::is_input_provider_matching(const process_identity_t &process, const filesystem::path &executable) const
{
    try
    {
        process_watch candidate(process.id);

        if((candidate.get_creation_time() != process.created) || !candidate.is_alive())
        {
            return false;
        }

        error_code error;
        return filesystem::equivalent(candidate.get_executable_path(), executable, error) && !error;
    }
    catch(const exception &)
    {
        return false;
    }
}

void engine_host::initialize_runtime()
{
    runtime->get_clipboard = read_clipboard;
    runtime->set_clipboard = write_clipboard;

    runtime->send = [this](uint64_t session, const json &message)
    {
        server->send(session, message);
    };
}

void engine_host::report_server_diagnostic(exception_ptr error)
{
    try
    {
        rethrow_exception(move(error));
    }
    catch(const exception &current)
    {
        lock_guard lock(error_mutex);
        (cerr << get_localized_error_message(current)) << '\n';
    }
    catch(...)
    {
        lock_guard lock(error_mutex);
        engine_error current(error_key_t::unknown);
        (cerr << get_localized_error_message(current)) << '\n';
    }
}

void engine_host::record_server_failure(exception_ptr error)
{
    {
        lock_guard lock(error_mutex);

        if(!server_failure)
        {
            server_failure = move(error);
        }
    }

    stop_signal::get_instance().request();
}

void engine_host::throw_server_failure()
{
    exception_ptr failure;
    {
        lock_guard lock(error_mutex);
        failure = move(server_failure);
    }

    if(failure)
    {
        rethrow_exception(failure);
    }
}

void engine_host::initialize_input_provider(const vector<input_provider_configuration_t> &configuration_list)
{
    runtime->provider.launch_process = [this](const input_provider_configuration_t &definition)
    {
        return launch_input_provider(definition);
    };

    runtime->provider.stop_process = [this](const process_identity_t &process)
    {
        stop_input_provider(process);
    };

    runtime->provider.is_process_alive = [this](const process_identity_t &process)
    {
        return is_input_provider_alive(process);
    };

    runtime->provider.is_process_matching = [this](const process_identity_t &process, const filesystem::path &executable)
    {
        return is_input_provider_matching(process, executable);
    };

    runtime->provider.close_session = [this](uint64_t session)
    {
        server->disconnect(session);
    };

    runtime->provider.on_exhausted = [this](provider_role_key_t role)
    {
        record_server_failure(make_exception_ptr(engine_error(error_key_t::input_provider_exhausted, vector<string>{string(get_provider_role_key(role))})));
    };

    runtime->provider.configure(configuration_list);
}

void engine_host::handle_input_provider()
{
    auto now = chrono::steady_clock::now();

    if(now < next_provider_update)
    {
        return;
    }

    next_provider_update = now + PROVIDER_UPDATE_INTERVAL;
    lock_guard lock(runtime_mutex);
    runtime->update_input();
    runtime->provider.update(now);
}

bool engine_host::handle_tracking()
{
    return overlay_manager_instance->update_tracking(*runtime);
}

void engine_host::handle_keyboard()
{
    if(physical_keyboard)
    {
        physical_keyboard->update(*runtime);
    }
}

void engine_host::handle_desktop()
{
    if(desktop)
    {
        try
        {
            desktop->update(*runtime);
        }
        catch(...)
        {
            report_server_diagnostic(current_exception());
        }
    }
}

void engine_host::handle_rendering(const service_frame_t &frame)
{
    overlay_manager_instance->render(*runtime, frame);
}

bool engine_host::handle_frame()
{
    service_frame_t frame;
    {
        lock_guard lock(runtime_mutex);

        if(!handle_tracking())
        {
            return false;
        }

        frame = runtime->get_frame_snapshot();
    }

    handle_rendering(frame);
    return true;
}

void engine_host::shutdown()
{
    if(shutdown_complete)
    {
        return;
    }

    if(bootstrap)
    {
        bootstrap->close();
    }

    if(server)
    {
        server->close();
    }

    physical_keyboard.reset();
    desktop.reset();

    if(runtime)
    {
        lock_guard lock(runtime_mutex);
        runtime->shutdown();
    }

    provider_process_map.clear();
    shutdown_complete = true;
}

bool engine_host::initialize()
{
    filesystem::path executable_directory = get_application_directory();
    u32string system_language = get_preferred_language();
    initialize_error_language(executable_directory / LANGUAGE_RELATIVE_PATH, system_language);
    bootstrap = make_unique<bootstrap_server>();

    if(!bootstrap->is_owner())
    {
        return false;
    }

    engine_configuration configuration(executable_directory / CONFIGURATION_FILE_NAME);
    desktop = make_unique<desktop_application>(configuration.get_desktop_executable(), configuration.get_desktop_argument_list());
    stop_signal::get_instance();

    try
    {
        physical_keyboard = make_unique<keyboard_broker>();

        physical_keyboard->on_desktop_requested = [this]()
        {
            try
            {
                desktop->request_toggle();
            }
            catch(...)
            {
                report_server_diagnostic(current_exception());
            }
        };

        physical_keyboard->on_language_requested = [this]()
        {
            runtime->switch_language();
        };
    }
    catch(...)
    {
        report_server_diagnostic(current_exception());
    }

    vr = make_unique<openvr_runtime>();
    input = make_unique<steamvr_input>(*vr->get_input(), executable_directory / STEAMVR_ACTION_MANIFEST_RELATIVE_PATH);
    int32_t adapter = static_cast<int32_t>(graphics_renderer::AUTOMATIC_ADAPTER);
    vr->get_system()->GetDXGIOutputInfo(&adapter);
    graphics = make_unique<graphics_renderer>(adapter);
    runtime = make_unique<service_runtime>();
    overlay_manager_instance = make_unique<overlay_manager>(*vr, *input, *graphics);
    server = make_unique<ipc_server>(configuration.get_ipc_service_port(), configuration.get_access_credential());
    initialize_runtime();
    initialize_input_provider(configuration.get_input_provider_list());

    auto request_handler = [this](uint64_t session, process_identity_t process, const json &request, ipc_server::reply respond)
    {
        lock_guard lock(runtime_mutex);
        runtime->execute(session, request, move(respond), process);
        desktop->observe_session(session, process);
    };

    auto disconnected_handler = [this](uint64_t session)
    {
        lock_guard lock(runtime_mutex);
        runtime->disconnect(session);
        desktop->disconnect_session(session);
    };

    auto diagnostic_handler = [this](exception_ptr error)
    {
        report_server_diagnostic(move(error));
    };

    auto failure_handler = [this](exception_ptr error)
    {
        record_server_failure(move(error));
    };

    server->start(request_handler, disconnected_handler, diagnostic_handler, failure_handler);
    bootstrap->publish(server->get_port(), server->get_access_credential(), server->get_public_key_fingerprint());
    {
        lock_guard lock(runtime_mutex);
        runtime->provider.start_all();
    }

    return true;
}

engine_host::engine_host() = default;

engine_host::~engine_host()
{
    try
    {
        shutdown();
    }
    catch(...)
    {
    }
}

int32_t engine_host::run()
{
    if(!initialize())
    {
        return 0;
    }

    while(!stop_signal::get_instance().is_requested())
    {
        bool frame_ready = vr->wait_frame_sync(FRAME_SYNC_TIMEOUT_MILLISECOND);
        throw_server_failure();
        handle_input_provider();
        throw_server_failure();
        {
            lock_guard lock(runtime_mutex);
            handle_keyboard();
            handle_desktop();
        }

        if(!frame_ready)
        {
            continue;
        }

        if(!handle_frame())
        {
            break;
        }
    }

    shutdown();
    throw_server_failure();
    return 0;
}