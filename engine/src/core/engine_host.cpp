#include "engine_host.h"
#include "ime_configuration.h"
#include "common/error.h"
#include "common/protocol_key.h"
#include "core/input_provider_manager.h"
#include "core/engine_configuration.h"
#include "core/desktop_application.h"
#include "core/application_registry.h"
#include "core/service_runtime.h"
#include "driver/ipc/ipc_server.h"
#include "driver/steamvr/openvr_runtime.h"
#include "driver/steamvr/check_vr.h"
#include "driver/steamvr/overlay_manager.h"
#include "driver/steamvr/steamvr_input.h"
#include "driver/process/application_environment.h"
#include "driver/process/process_watch.h"
#include "driver/ipc/bootstrap_server.h"
#include "driver/clipboard/clipboard.h"
#include "driver/clipboard/clipboard_image_writer.h"
#include "driver/steamvr/vr_screenshot.h"
#include "driver/steamvr/screenshot_toast.h"
#include "driver/graphics/graphics_renderer.h"
#include "driver/graphics/screen_helper_client.h"
#include "driver/graphics/desktop_pointer_input.h"
#include "driver/keyboard/desktop_keyboard_input.h"
#include "driver/keyboard/keyboard_broker.h"
#include "driver/process/stop_signal.h"
#include "localization/error_language.h"
#include "serialization/error_encode.h"
#include <asio/post.hpp>
#include <asio/thread_pool.hpp>
#include <json.hpp>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <system_error>
#include <vector>
#include <exception>
#include <filesystem>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

using namespace std;

chrono::steady_clock::time_point engine_host::get_provider_update_deadline(chrono::steady_clock::time_point now)
{
    auto timeout = chrono::duration_cast<chrono::steady_clock::duration>(PROVIDER_UPDATE_INTERVAL);
    auto latest = chrono::steady_clock::time_point::max() - timeout;
    return (now >= latest) ? chrono::steady_clock::time_point::max() : (now + timeout);
}

chrono::steady_clock::time_point engine_host::get_provider_shutdown_deadline(chrono::steady_clock::time_point now)
{
    auto timeout = chrono::duration_cast<chrono::steady_clock::duration>(PROVIDER_SHUTDOWN_TIMEOUT);
    auto latest = chrono::steady_clock::time_point::max() - timeout;
    return (now >= latest) ? chrono::steady_clock::time_point::max() : (now + timeout);
}

function<optional<process_identity_t>()> engine_host::launch_input_provider(const input_provider_configuration_t &definition)
{
    packaged_task<unique_ptr<process_watch>()> launch([definition]()
    {
        return make_unique<process_watch>(definition.executable, definition.argument_list, process_launch_option_t{{}, {}, definition.run_as_administrator});
    });

    auto result = make_shared<future<unique_ptr<process_watch>>>(launch.get_future());
    thread(move(launch)).detach();
    return [this, result]() -> optional<process_identity_t>
    {
        if(result->wait_for(0ms) != future_status::ready)
        {
            return {};
        }

        auto process = result->get();
        process_identity_t identity{process->get_pid(), process->get_creation_time()};
        provider_process_map.insert_or_assign(identity.id, move(process));
        return identity;
    };
}

void engine_host::stop_input_provider(const process_identity_t &process) noexcept
{
    auto found = provider_process_map.find(process.id);

    if((found != provider_process_map.end()) && (found->second->get_creation_time() == process.created))
    {
        if(provider_shutdown_active)
        {
            provider_shutdown_list.push_back(move(found->second));
        }
        else
        {
            found->second->request_termination();

            if(found->second->is_alive())
            {
                return;
            }
        }

        provider_process_map.erase(found);
    }
}

void engine_host::wait_for_input_provider_shutdown() noexcept
{
    for(const auto &process : provider_shutdown_list)
    {
        auto now = chrono::steady_clock::now();

        if(now < provider_shutdown_deadline)
        {
            process->wait_for_exit(chrono::duration_cast<chrono::milliseconds>(provider_shutdown_deadline - now));
        }
    }

    provider_shutdown_list.clear();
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
    clipboard_worker = make_unique<asio::thread_pool>(1u);

    runtime->read_clipboard_async = [this](const function<void(const json &)> &respond)
    {
        if(clipboard_request_count.load() >= CLIPBOARD_REQUEST_LIMIT)
        {
            respond(json{{get_response_key(response_key_t::ok), true}, {get_response_key(response_key_t::value), nullptr}});
            return;
        }

        clipboard_request_count.fetch_add(1u);

        try
        {
            asio::post(*clipboard_worker, [this, respond]()
            {
                try
                {
                    json response;

                    try
                    {
                        auto value = read_clipboard();
                        response = json{{get_response_key(response_key_t::ok), true}, {get_response_key(response_key_t::value), value ? json(convert_u32str_to_str(*value)) : json(nullptr)}};
                    }
                    catch(const exception &error)
                    {
                        response = json{{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), encode_error_payload(error)}};
                    }

                    respond(response);
                }
                catch(...)
                {
                    report_server_diagnostic(current_exception());
                }

                clipboard_request_count.fetch_sub(1u);
            });
        }
        catch(...)
        {
            clipboard_request_count.fetch_sub(1u);
            throw;
        }
    };

    runtime->set_clipboard = write_clipboard;
    desktop_pointer = make_unique<desktop_pointer_input>();
    desktop_keyboard = make_unique<desktop_keyboard_input>();

    runtime->inject_screen_pointer = [this](uint64_t screen_id, double horizontal, double vertical, string_view action, int64_t steps, bool horizontal_scroll)
    {
        if(screen_helper_client::get_configured())
        {
            return screen_input_helper && screen_input_helper->inject_pointer(screen_id, horizontal, vertical, action, steps, horizontal_scroll);
        }

        if(action == "release")
        {
            return desktop_pointer->release_pointer();
        }

        auto selected = ranges::find(screen_input_list, screen_id, &screen_info_t::screen_id);
        return (selected != screen_input_list.end()) && desktop_pointer->send_pointer(*selected, horizontal, vertical, action, steps, horizontal_scroll);
    };

    runtime->inject_screen_keyboard = [this](uint64_t screen_id, const desktop_keyboard_command_t &command, string_view value)
    {
        if(screen_helper_client::get_configured())
        {
            return screen_input_helper && screen_input_helper->inject_keyboard(screen_id, command, value);
        }

        if(command.action == desktop_keyboard_action_t::release)
        {
            return desktop_keyboard->send_keyboard(command, value);
        }

        return (ranges::find(screen_input_list, screen_id, &screen_info_t::screen_id) != screen_input_list.end()) && desktop_keyboard->send_keyboard(command, value);
    };

    if(screen_helper_client::get_configured())
    {
        runtime->confirm_screen_pointer_release = [this](uint64_t screen_id) -> optional<bool>
        {
            return screen_input_helper ? screen_input_helper->confirm_pointer_release(screen_id) : optional<bool>{false};
        };

        runtime->confirm_screen_keyboard_release = [this](uint64_t screen_id) -> optional<bool>
        {
            return screen_input_helper ? screen_input_helper->confirm_keyboard_release(screen_id) : optional<bool>{false};
        };
    }

    runtime->try_send = [this](uint64_t session, const json &message)
    {
        if(!server->send(session, message))
        {
            return false;
        }

        auto type = parse_event_type_key(message.value(get_common_key(common_key_t::event_type), string{}));

        if((type == event_type_key_t::pointer) || ((type == event_type_key_t::key_down) || (type == event_type_key_t::key_up)))
        {
            input_revision++;
        }

        return true;
    };

    runtime->send = [this](uint64_t session, const json &message)
    {
        runtime->try_send(session, message);
    };

    runtime->broadcast_event = [this](const json &message)
    {
        server->broadcast_event(message);
    };

    runtime->list_application = [this](uint64_t session, process_identity_t process)
    {
        return application->get_snapshot_list(session, process, *runtime);
    };

    runtime->terminate_application = [this](uint64_t session, process_identity_t process, uint64_t target)
    {
        REQUIRE(!runtime->provider.get_role(session).has_value(), error_key_t::invalid_input_provider_role);
        return application->terminate(session, process, target, *runtime, desktop->get_session_id());
    };

    runtime->close_application_window = [this](uint64_t session, process_identity_t process, uint64_t target, uint64_t window)
    {
        REQUIRE(!runtime->provider.get_role(session).has_value(), error_key_t::invalid_input_provider_role);
        return application->request_window_close(session, process, target, window, *runtime, desktop->get_session_id());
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
    runtime->provider.begin_process_launch = [this](const input_provider_configuration_t &definition)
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
        if(!stop_signal::get_instance().is_requested())
        {
            record_server_failure(make_exception_ptr(engine_error(error_key_t::input_provider_exhausted, vector<string>{string(get_provider_role_key(role))})));
        }
    };

    runtime->provider.configure(configuration_list);
    const filesystem::path PROFILE_PATH(get_environment_value(USER_PROFILE_ENVIRONMENT_NAME));
    REQUIRE(!PROFILE_PATH.empty() && PROFILE_PATH.is_absolute(), error_key_t::configuration_read_failed, "USERPROFILE");
    const filesystem::path CONFIGURATION_PATH = PROFILE_PATH / IME_CONFIGURATION_RELATIVE_PATH;
    ime_configuration_instance = make_unique<ime_configuration>(CONFIGURATION_PATH, convert_u32str_to_str(get_preferred_language()));
    runtime->provider.set_default_ime(ime_configuration_instance->get_name(), ime_configuration_instance->get_language());

    runtime->provider.on_default_ime_changed = [this](const u32string &name, const string &language)
    {
        ime_configuration_instance->set_default(name, language);
    };
}

void engine_host::handle_input_provider()
{
    auto now = chrono::steady_clock::now();

    if(now < next_provider_update)
    {
        return;
    }

    next_provider_update = get_provider_update_deadline(now);
    lock_guard lock(runtime_mutex);
    runtime->provider.update(now);
    runtime->update_input();

    erase_if(provider_process_map, [](const auto &entry)
    {
        return !entry.second->is_alive();
    });
}

bool engine_host::can_connect_steamvr(const steamvr_process_t &process, bool (*is_ipc_ready)(uint32_t)) const
{
    if((!process.server || !process.monitor) || (quitting_steamvr_server && quitting_steamvr_server->is_alive()))
    {
        return false;
    }

    const process_identity_t CANDIDATE{process.server->get_pid(), process.server->get_creation_time()};

    if(quitting_steamvr_server && (CANDIDATE == process_identity_t{quitting_steamvr_server->get_pid(), quitting_steamvr_server->get_creation_time()}))
    {
        return false;
    }

    return (process.server->is_alive() && process.monitor->is_alive()) && is_ipc_ready(CANDIDATE.id);
}

void engine_host::connect_steamvr()
{
    auto now = chrono::steady_clock::now();

    if(now < next_steamvr_attempt)
    {
        return;
    }

    next_steamvr_attempt = now + STEAMVR_RETRY_INTERVAL;

    try
    {
        auto process = openvr_runtime::find_running_process_pair();

        if(!can_connect_steamvr(process, openvr_runtime::is_ipc_ready) || (!process.server->is_alive() || !process.monitor->is_alive()))
        {
            return;
        }

        auto next_vr = make_unique<openvr_runtime>();
        auto next_input = make_unique<steamvr_input>(*next_vr->get_input(), action_manifest);
        int32_t adapter = graphics_renderer::AUTOMATIC_ADAPTER;
        next_vr->get_system()->GetDXGIOutputInfo(&adapter);
        unique_ptr<graphics_renderer> next_graphics;

        if(!graphics || (graphics_adapter != adapter))
        {
            next_graphics = make_unique<graphics_renderer>(adapter);
        }

        auto &renderer = next_graphics ? (*next_graphics) : (*graphics);
        auto next_overlay = make_unique<overlay_manager>(*next_vr, *next_input, renderer);
        auto next_screenshot = make_unique<vr_screenshot>(renderer);
        auto next_toast = make_unique<screenshot_toast>(*next_vr->get_system(), *next_vr->get_overlay(), renderer, get_preferred_language());

        if(!process.server->is_alive() || !process.monitor->is_alive())
        {
            next_overlay->abandon_handles();
            return;
        }

        if(next_graphics)
        {
            graphics = move(next_graphics);
            graphics_adapter = adapter;
        }

        steamvr_server = move(process.server);
        vr = move(next_vr);
        input = move(next_input);
        overlay_manager_instance = move(next_overlay);
        screenshot = move(next_screenshot);
        screenshot_toast_instance = move(next_toast);
        quitting_steamvr_server.reset();
    }
    catch(const exception &)
    {
        report_server_diagnostic(current_exception());
    }
}

void engine_host::disconnect_steamvr()
{
    screenshot_requested = screenshot_target_t::none;
    clipboard_screenshot_target = screenshot_target_t::none;
    copied_screenshot_target = screenshot_target_t::none;
    screenshot_wait_frame_count = 0u;
    screenshot.reset();

    if(screenshot_toast_instance)
    {
        screenshot_toast_instance->abandon_handle();
        screenshot_toast_instance.reset();
    }

    keyboard_mode_toast_requested.reset();

    if(screenshot_clipboard)
    {
        screenshot_clipboard->cancel_image();
    }

    if(overlay_manager_instance)
    {
        overlay_manager_instance->abandon_handles();
        overlay_manager_instance.reset();
        publish_screen_state();
    }

    input.reset();
    vr.reset();
    steamvr_server.reset();
    next_steamvr_attempt = chrono::steady_clock::now() + STEAMVR_RETRY_INTERVAL;
    lock_guard lock(runtime_mutex);
    runtime->suspend_tracking();
}

void engine_host::handle_steamvr_quit()
{
    quitting_steamvr_server = move(steamvr_server);
    disconnect_steamvr();
}

bool engine_host::handle_steamvr_frame()
{
    if(!steamvr_server->is_alive())
    {
        handle_steamvr_quit();
        return true;
    }

    bool waiting = true;

    try
    {
        bool frame_ready = vr->wait_frame_sync(FRAME_SYNC_TIMEOUT_MILLISECOND);
        waiting = false;

        if(stop_signal::get_instance().is_requested())
        {
            return false;
        }

        if(!steamvr_server->is_alive())
        {
            handle_steamvr_quit();
            return true;
        }

        if(frame_ready)
        {
            if(!handle_frame())
            {
                handle_steamvr_quit();
                return true;
            }
        }
        else
        {
            if(overlay_manager_instance->process_quit_event())
            {
                handle_steamvr_quit();
                return true;
            }

            overlay_manager_instance->update_input_priority();
            {
                lock_guard lock(runtime_mutex);

                for(const u32string &hand : {U"left", U"right"})
                {
                    runtime->update_global_pointer(hand, input->get_controller_input(hand));
                }
            }

            discard_missing_window_list();
        }

        handle_screenshot(frame_ready);
    }
    catch(const engine_error &error)
    {
        if(steamvr_server && !steamvr_server->is_alive())
        {
            report_server_diagnostic(current_exception());
            handle_steamvr_quit();
        }
        else if(waiting || is_steamvr_connection_error(error))
        {
            report_server_diagnostic(current_exception());
            disconnect_steamvr();
        }
        else if((error.get_key() == error_key_t::openvr_input_call_failed) || (error.get_key() == error_key_t::openvr_overlay_call_failed))
        {
            report_server_diagnostic(current_exception());
        }
        else
        {
            throw;
        }
    }

    return true;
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

void engine_host::discard_missing_window_list()
{
    service_frame_t frame;
    {
        lock_guard lock(runtime_mutex);
        frame = runtime->get_frame_snapshot();
    }

    overlay_manager_instance->discard_missing_window_list(frame);
    publish_screen_state();
}

void engine_host::handle_rendering(const service_frame_t &frame)
{
    overlay_manager_instance->render(*runtime, frame);
    publish_screen_state();
}

void engine_host::publish_screen_state()
{
    auto helper = graphics->get_screen_helper();
    auto screen_list = helper ? vector<screen_info_t>{} : graphics->get_screen_list();
    auto change_list = graphics->take_screen_state_list();
    lock_guard lock(runtime_mutex);
    screen_input_helper.swap(helper);
    screen_input_list.swap(screen_list);

    for(const auto &change : change_list)
    {
        auto surface = runtime->get_surface_by_id(change.window);

        if(surface)
        {
            runtime->report_screen_state(*surface, change.screen_id, change.available, change.width, change.height, change.capture_frame_rate, change.render_frame_rate);
        }
    }
}

void engine_host::request_screenshot_capture(bool frame_ready)
{
    if(frame_ready && (screenshot_wait_frame_count > 0u))
    {
        screenshot_wait_frame_count--;
    }

    if(screenshot_requested == screenshot_target_t::global)
    {
        if(screenshot_toast_instance->hide_toast() || screenshot_toast_instance->get_visible())
        {
            // Frame sync occurs at the start of a frame. Wait through one complete hidden frame.
            screenshot_wait_frame_count = SCREENSHOT_HIDE_FRAME_COUNT;
        }

        if(screenshot_wait_frame_count == 0u)
        {
            screenshot_requested = screenshot_target_t::none;
            screenshot->request_capture();
        }
    }
    else if(screenshot_requested == screenshot_target_t::window)
    {
        screenshot_requested = screenshot_target_t::none;
        {
            lock_guard lock(runtime_mutex);
            auto window = runtime->get_surface_by_id(screenshot_window_id);

            if(!window || ((!window->visible || !window->enabled) || window->auxiliary))
            {
                return;
            }
        }

        screenshot->request_window_capture(graphics->get_rendered_texture(screenshot_window_id));
    }
}

void engine_host::handle_screenshot(bool frame_ready)
{
    if((!screenshot || !screenshot_clipboard) || !screenshot_toast_instance)
    {
        return;
    }

    auto now = chrono::steady_clock::now();

    try
    {
        request_screenshot_capture(frame_ready);

        if(auto image = screenshot->update(now))
        {
            screenshot_clipboard->submit_image(*image, now);
            clipboard_screenshot_target = image->target;
        }
    }
    catch(...)
    {
        screenshot_requested = screenshot_target_t::none;
        screenshot->cancel_capture();
        report_server_diagnostic(current_exception());
    }

    try
    {
        if(screenshot_clipboard->update(now))
        {
            copied_screenshot_target = exchange(clipboard_screenshot_target, screenshot_target_t::none);
            screenshot_toast_next_attempt = {};
            screenshot_toast_retry_deadline = {};
        }
    }
    catch(...)
    {
        clipboard_screenshot_target = screenshot_target_t::none;
        screenshot_clipboard->cancel_image();
        report_server_diagnostic(current_exception());
    }

    try
    {
        if(((copied_screenshot_target != screenshot_target_t::none) && (screenshot_requested != screenshot_target_t::global)) && !screenshot->get_global_capture_pending())
        {
            auto toast_now = chrono::steady_clock::now();

            if(screenshot_toast_retry_deadline == chrono::steady_clock::time_point{})
            {
                screenshot_toast_retry_deadline = toast_now + SCREENSHOT_TOAST_RETRY_DURATION;
            }

            if(toast_now >= screenshot_toast_retry_deadline)
            {
                copied_screenshot_target = screenshot_target_t::none;
            }
            else if(toast_now >= screenshot_toast_next_attempt)
            {
                screenshot_toast_next_attempt = toast_now + SCREENSHOT_TOAST_RETRY_INTERVAL;
                screenshot_toast_instance->show_toast(copied_screenshot_target, toast_now);
                copied_screenshot_target = screenshot_target_t::none;
            }
        }
        else if((keyboard_mode_toast_requested && (screenshot_requested != screenshot_target_t::global)) && !screenshot->get_global_capture_pending())
        {
            screenshot_toast_instance->show_message((*keyboard_mode_toast_requested) ? U"keyboard_mode_physical" : U"keyboard_mode_virtual", chrono::steady_clock::now());
            keyboard_mode_toast_requested.reset();
        }

        if(screenshot_toast_instance->update())
        {
            screenshot_wait_frame_count = SCREENSHOT_HIDE_FRAME_COUNT;
        }
    }
    catch(...)
    {
        report_server_diagnostic(current_exception());
    }
}

bool engine_host::handle_frame()
{
    service_frame_t frame;
    {
        unique_lock lock(runtime_mutex);
        auto previous_input = input_revision;
        auto deadline = chrono::steady_clock::now() + INPUT_PRESENT_BUDGET;

        if(!handle_tracking())
        {
            return false;
        }

        if((previous_input != input_revision) && (present_revision == snapshot_revision))
        {
            // IPC applies a present under the same lock. Release it only for
            // the remaining input budget, so a fast reply can use this frame.

            present_ready.wait_until(lock, deadline, [this]()
            {
                return present_revision != snapshot_revision;
            });
        }

        snapshot_revision = present_revision;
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

    stop_signal::get_instance().request();
    exception_ptr runtime_shutdown_error;
    {
        lock_guard lock(runtime_mutex);
        provider_shutdown_list.reserve(provider_process_map.size());
        provider_shutdown_active = true;

        try
        {
            if(runtime)
            {
                runtime->shutdown();
            }
        }
        catch(...)
        {
            runtime_shutdown_error = current_exception();
        }

        for(auto &[id, process] : provider_process_map)
        {
            provider_shutdown_list.push_back(move(process));
        }

        provider_process_map.clear();
    }

    if(bootstrap)
    {
        bootstrap->close();
    }

    if(server)
    {
        server->close();
    }

    provider_shutdown_deadline = get_provider_shutdown_deadline(chrono::steady_clock::now());
    wait_for_input_provider_shutdown();

    if(clipboard_worker)
    {
        clipboard_worker->stop();
        clipboard_worker->join();
        clipboard_worker.reset();
    }

    screenshot_requested = screenshot_target_t::none;
    screenshot_toast_instance.reset();
    screenshot_clipboard.reset();
    screenshot.reset();
    physical_keyboard.reset();
    desktop.reset();
    application.reset();
    shutdown_complete = true;

    if(runtime_shutdown_error)
    {
        rethrow_exception(runtime_shutdown_error);
    }
}

bool engine_host::initialize(bool persist_configuration)
{
    filesystem::path executable_directory = get_application_directory();
    u32string system_language = get_preferred_language();
    initialize_error_language({}, system_language);
    bootstrap = make_unique<bootstrap_server>();

    if(!bootstrap->is_owner())
    {
        return false;
    }

    engine_configuration configuration(executable_directory / CONFIGURATION_FILE_NAME, persist_configuration);
    desktop = make_unique<desktop_application>(configuration.get_desktop_executable(), configuration.get_desktop_argument_list(), configuration.get_desktop_run_as_administrator());
    application = make_unique<application_registry>();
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

        physical_keyboard->on_physical_mode_changed = [this](bool enabled)
        {
            keyboard_mode_toast_requested = enabled;
        };

        physical_keyboard->on_screenshot_requested = [this](screenshot_target_t target)
        {
            screenshot_requested = target;
            screenshot_window_id = runtime->get_current_window_id();
        };
    }
    catch(...)
    {
        report_server_diagnostic(current_exception());
    }

    action_manifest = executable_directory / STEAMVR_ACTION_MANIFEST_RELATIVE_PATH;
    screenshot_clipboard = make_unique<clipboard_image_writer>();
    runtime = make_unique<service_runtime>();
    server = make_unique<ipc_server>(configuration.get_ipc_service_port(), configuration.get_access_credential());
    initialize_runtime();
    initialize_input_provider(configuration.get_input_provider_list());

    auto request_handler = [this](uint64_t session, process_identity_t process, const json &request, ipc_server::reply respond)
    {
        lock_guard lock(runtime_mutex);

        if(provider_shutdown_active)
        {
            respond(json{{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), encode_error_payload(engine_error(error_key_t::service_stopped))}});
            return;
        }

        runtime->subscribe_tracking(session);
        application->observe_session(session, process, server->get_session_name(session));
        desktop->observe_session(session, process);
        runtime->execute(session, request, move(respond), process);

        if(request.at(get_request_key(request_key_t::op)).get_ref<const string &>() == get_operation_key(operation_key_t::present))
        {
            present_revision++;
            present_ready.notify_one();
        }
    };

    auto disconnected_handler = [this](uint64_t session)
    {
        lock_guard lock(runtime_mutex);
        runtime->disconnect(session);
        application->disconnect_session(session);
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

        try
        {
            desktop->start_hidden();
        }
        catch(...)
        {
            report_server_diagnostic(current_exception());
        }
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

int32_t engine_host::run(bool persist_configuration)
{
    if(!initialize(persist_configuration))
    {
        return 0;
    }

    while(!stop_signal::get_instance().is_requested())
    {
        throw_server_failure();

        if(stop_signal::get_instance().is_requested())
        {
            break;
        }

        handle_input_provider();
        throw_server_failure();
        {
            lock_guard lock(runtime_mutex);
            handle_keyboard();
            handle_desktop();
        }

        if(!vr)
        {
            connect_steamvr();

            if(!vr)
            {
                screenshot_requested = screenshot_target_t::none;
                this_thread::sleep_for(IDLE_UPDATE_INTERVAL);
                continue;
            }
        }

        if(!handle_steamvr_frame())
        {
            break;
        }
    }

    shutdown();
    throw_server_failure();
    return 0;
}