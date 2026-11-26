#include "ui_runtime.h"
#include "easyvrui/serialization/wire_value.h"
#include "input/input_provider_wire.h"
#include "easyvrui/common/require.h"
#include "common/value_validation.h"
#include "ui_runtime_state.h"
#include "easyvrui/serialization/protocol_key.h"
#include "input/input_provider.h"
#include "control/window.h"
#include "control/screen.h"
#include "control/scrollpanel.h"
#include "control/text_editor.h"
#include "serialization/property_encode.h"
#include "serialization/error_encode.h"
#include "common/text_encoding.h"
#include "render/command_renderer.h"
#include <json.hpp>
#include <magic_enum/magic_enum.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    ui_runtime &ui_runtime::get_current()
    {
        thread_local ui_runtime runtime;
        return runtime;
    }

    ui_runtime::~ui_runtime()
    {
        stopped = true;

        for(uint64_t id : window_list)
        {
            if(auto item = get_window_by_id(id))
            {
                item->closed = true;
                item->loaded = false;
            }
        }

        auto retained = move(object_map);
        window_list.clear();
        retained.clear();
        state->service.retire_connection();
        lifetime.reset();
    }

    void ui_runtime::finish_run()
    {
        exception_ptr failure;

        try
        {
            state->service.drain();
        }
        catch(...)
        {
            failure = current_exception();
        }

        if((failure || stopped) || !get_has_window())
        {
            try
            {
                state->service.close();
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
    }

    connection &ui_runtime::get_connection()
    {
        return state->service;
    }

    void ui_runtime::set_session_name(const u32string &session_name)
    {
        state->service.set_session_name(session_name);
    }

    const u32string &ui_runtime::get_session_name() const
    {
        return state->service.get_session_name();
    }

    void ui_runtime::register_control(control_base &item)
    {
        uint64_t id = next_id++;
        object_record_map.emplace(&item, object_record_t{id, 0u});

        try
        {
            object_map.emplace(id, shared_ptr<control_base>(shared_ptr<control_base>{}, &item));
        }
        catch(...)
        {
            object_record_map.erase(&item);
            throw;
        }
    }

    void ui_runtime::unregister_control(control_base &item)
    {
        auto found = object_record_map.find(&item);

        if(found == object_record_map.end())
        {
            return;
        }

        uint64_t id = found->second.id;
        erase(window_list, id);
        object_map.erase(id);
        reference_pose_map.erase(id);
        state->surface_map.erase(id);

        if(state->menu_alt_window == id)
        {
            set_menu_alt_window(0u);
        }

        if(state->route_window == id)
        {
            state->route_window = 0u;
            state->key_modifier = {};
            input_ui_requested = false;
        }

        state->window_focus_map.erase(id);
        state->window_focus_revision_map.erase(id);
        state->pending_window_focus_map.erase(id);
        state->window_focus_barrier_set.erase(id);

        for(auto &[window, selected] : state->window_focus_map)
        {
            if(selected == id)
            {
                selected = 0u;
            }
        }

        object_record_map.erase(found);
    }

    void ui_runtime::register_window(window &item)
    {
        uint64_t id = get_id(item);

        if(ranges::find(window_list, id) == window_list.end())
        {
            window_list.push_back(id);
        }
    }

    void ui_runtime::clear_reference_pose(window &item)
    {
        reference_pose_map.erase(get_id(item));
    }

    bool ui_runtime::get_has_window() const
    {
        return ranges::any_of(window_list, [this](uint64_t id)
        {
            auto item = get_window_by_id(id);
            return item && (!item->get_closed() && item->loaded);
        });
    }

    void ui_runtime::send_request(json request)
    {
        if(state->service.get_connected())
        {
            state->service.send(move(request));
        }
    }

    void ui_runtime::pump_message_list()
    {
        try
        {
            state->service.pump();
        }
        catch(const exception &error)
        {
            if(state->service.get_has_disconnected_session())
            {
                try
                {
                    reset_input_session(encode_error_payload(error));
                }
                catch(...)
                {
                }
            }

            throw;
        }

        bool pending_input = (input_hide_pending || input_show_pending) || input_ui_open;
        bool active_window = (active != 0u) || (state->route_window != 0u);
        bool initialized_session = ((component_session || component_registration_pending) || state->initial_tracking_requested) || has_tracking;

        if(state->service.get_has_disconnected_session() && ((pending_input || active_window) || initialized_session))
        {
            reset_input_session({{get_common_key(common_key_t::language_key), get_language_key(error_key_t::service_disconnected)}});
        }
    }

    void ui_runtime::reset_input_session(const json &error)
    {
        state->service.close();

        if(auto provider = exchange(input_provider::get_current_provider(), nullptr))
        {
            provider->registering = false;
            provider->registered = false;
            provider->registered_session_id = 0u;
            provider->draining = false;
            provider->drain_ack_pending = false;
            provider->drain_ack_sent = false;
            provider->pending_send_count = 0u;
            provider->state = {};
            provider->provider_list.clear();
        }

        release_input_bar(true);
        state->route_window = 0u;
        set_menu_alt_window(0u);
        state->key_modifier = {};
        state->dispatch_window = 0u;
        state->pending_focus_select_global = false;
        state->pending_window_focus_map.clear();
        state->window_focus_barrier_set.clear();
        input_ui_open = false;
        input_ui_requested = false;
        input_show_pending = false;
        input_hide_pending = false;
        input_control = 0u;
        input_window = 0u;
        pending_focus.reset();
        focus_barrier = false;
        state->input_rectangle = nullptr;
        state->explicit_input_window = 0u;
        state->surface_map.clear();
        state->present_retry_list.clear();
        state->present_inflight = false;
        state->initial_tracking_requested = false;
        has_tracking = false;

        for(const auto &name : {HEAD_FRAME_NAME, BODY_FRAME_NAME, LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            frame_map[name] = nullopt;
        }

        state->controller_input_map.clear();
        state->pointer_scroll_map.clear();
        state->window_rotation_map.clear();
        reference_pose_map.clear();
        auto selector = state->input_selector.surface;
        state->input_selector = {};

        if(selector && !selector->get_closed())
        {
            close(selector, dialog_result_t::cancel, U"service_disconnected", true);
        }

        auto registration_callback = move(state->provider_registration_callback);
        component_session = false;
        component_registration_pending = false;
        auto callback_list = move(state->hide_callback_list);
        state->hide_callback_list.clear();
        auto show_callback_map = move(state->input_show_callback_map);
        state->input_show_callback_map.clear();
        exception_ptr failure;

        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            auto &pointer = pointer_map.at(hand);

            try
            {
                handle_pointer_lost(hand);
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }

            uint64_t capture_generation = pointer.capture_generation;
            pointer = {};
            pointer.capture_generation = capture_generation;
            pointer.release_required = true;
            pointer.grip_release_required = true;
        }

        try
        {
            apply_focus(0u);
            activate(0u);
        }
        catch(...)
        {
            focus = 0u;
            active = 0u;

            if(!failure)
            {
                failure = current_exception();
            }
        }

        state->window_focus_map.clear();

        for(auto &[id, callback] : show_callback_map)
        {
            if(callback)
            {
                try
                {
                    callback({{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::response)}, {get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), error}});
                }
                catch(...)
                {
                    if(!failure)
                    {
                        failure = current_exception();
                    }
                }
            }
        }

        for(auto &callback : callback_list)
        {
            try
            {
                callback({{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::response)}, {get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), error}});
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        if(registration_callback)
        {
            try
            {
                registration_callback({{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::response)}, {get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), error}});
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
    }

    void ui_runtime::wait_for_activity(optional<chrono::steady_clock::time_point> deadline)
    {
        if(get_has_pointer_scroll())
        {
            auto next_scroll = chrono::steady_clock::now() + chrono::milliseconds(JOYSTICK_SCROLL_INTERVAL_MILLISECOND);

            if(!deadline || (next_scroll < *deadline))
            {
                deadline = next_scroll;
            }
        }

        auto focused = get_widget(focus);
        auto editor = focused ? focused->get_editor() : nullptr;

        if(editor && is_interactable(*focused))
        {
            auto now = chrono::steady_clock::now();
            int64_t elapsed = chrono::duration_cast<chrono::milliseconds>(now.time_since_epoch()).count();
            auto next_blink = now + chrono::milliseconds(CARET_BLINK_INTERVAL_MILLISECOND - (elapsed % CARET_BLINK_INTERVAL_MILLISECOND));

            if(!deadline || (next_blink < *deadline))
            {
                deadline = next_blink;
            }
        }

        auto idle_deadline = chrono::steady_clock::now() + chrono::milliseconds(IDLE_WAKE_INTERVAL_MILLISECOND);

        if(!deadline || (idle_deadline < *deadline))
        {
            deadline = idle_deadline;
        }

        state->service.wait_until(deadline);
    }

    bool ui_runtime::get_component_session() const
    {
        return component_session;
    }

    void ui_runtime::complete_provider_registration(bool success)
    {
        if(component_registration_pending)
        {
            component_session = success;
            component_registration_pending = false;
        }

        state->provider_registration_callback = {};
    }

    void ui_runtime::prepare_provider_registration(reply completion)
    {
        REQUIRE(!component_session && !component_registration_pending, error_key_t::invalid_input_provider_role);
        component_registration_pending = true;
        state->provider_registration_callback = completion;

        try
        {
            state->service.open();

            hide_input_ui([this, completion](const json &response)
            {
                if(!response.value(get_response_key(response_key_t::ok), false))
                {
                    complete_provider_registration(false);
                    completion(response);
                    return;
                }

                try
                {
                    apply_focus(0u);
                    auto copy = window_list;

                    for(auto id : copy)
                    {
                        auto item = get_window_by_id(id);

                        if(item && !item->get_auxiliary())
                        {
                            close(item, dialog_result_t::cancel, U"input_provider_register", true);
                        }
                    }

                    completion(response);
                }
                catch(const exception &error)
                {
                    complete_provider_registration(false);
                    completion({{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), encode_error_payload(error)}});
                    throw;
                }
                catch(...)
                {
                    complete_provider_registration(false);
                    completion({{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), {{get_common_key(common_key_t::language_key), get_language_key(error_key_t::operation_failed)}}}});
                    throw;
                }
            });
        }
        catch(...)
        {
            complete_provider_registration(false);
            throw;
        }
    }

    void ui_runtime::hide_input_ui(reply completion)
    {
        state->explicit_input_window = 0u;
        request_input_hide(move(completion));
    }

    void ui_runtime::request_input_hide(reply completion)
    {
        input_ui_requested = false;
        sync_input_bar();

        if(completion)
        {
            state->hide_callback_list.push_back(move(completion));
        }

        if(input_hide_pending)
        {
            return;
        }

        input_hide_pending = true;

        if(!state->service.get_connected())
        {
            finish_input_hide({{get_response_key(response_key_t::ok), true}, {get_response_key(response_key_t::value), nullptr}});
            return;
        }

        try
        {
            state->service.send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::hide_input_ui)}}, [this](const json &response)
            {
                finish_input_hide(response);
            });
        }
        catch(const exception &error)
        {
            finish_input_hide({{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), encode_error_payload(error)}});
            throw;
        }
    }

    void ui_runtime::finish_input_hide(const json &response)
    {
        input_hide_pending = false;

        if(response.value(get_response_key(response_key_t::ok), false))
        {
            input_ui_open = false;
            input_control = 0u;
            input_window = 0u;
            state->input_rectangle = nullptr;
        }

        auto callback_list = move(state->hide_callback_list);
        state->hide_callback_list.clear();
        exception_ptr failure;

        for(auto &callback : callback_list)
        {
            try
            {
                callback(response);
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        try
        {
            if(response.value(get_response_key(response_key_t::ok), false))
            {
                sync_input_ui();
            }
        }
        catch(...)
        {
            if(!failure)
            {
                failure = current_exception();
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
    }

    void ui_runtime::show_input_ui(window &item, const rectangle_t &rectangle, reply completion)
    {
        send_input_ui(item, rectangle, {true, true}, move(completion), true);
    }

    void ui_runtime::send_input_ui(window &item, const rectangle_t &rectangle, input_capability_t capability, reply completion, bool explicit_request)
    {
        REQUIRE((!component_session && !item.get_auxiliary()) && (state->input_selector.surface.get() != &item), error_key_t::invalid_input_provider_role);
        uint64_t id = get_id(item);
        REQUIRE((state->route_window == id) && is_interactable(item), error_key_t::window_activation_failed);

        if(input_hide_pending)
        {
            hide_input_ui([this, id, rectangle, capability, explicit_request, completion = move(completion)](const json &response) mutable
            {
                auto current = get_window_by_id(id);
                bool acknowledged = response.value(get_response_key(response_key_t::ok), false);

                if((acknowledged && (current && is_interactable(*current))) && (state->route_window == id))
                {
                    send_input_ui(*current, rectangle, capability, move(completion), explicit_request);
                }
                else if(completion)
                {
                    if(acknowledged)
                    {
                        engine_error error(error_key_t::window_activation_failed);
                        completion({{get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), encode_error_payload(error)}});
                    }
                    else
                    {
                        completion(response);
                    }
                }
            });

            return;
        }

        input_ui_requested = true;
        json area{{get_common_key(common_key_t::left), rectangle.left}, {get_common_key(common_key_t::top), rectangle.top}, {get_common_key(common_key_t::width), rectangle.width}, {get_common_key(common_key_t::height), rectangle.height}};
        uint64_t request = state->next_input_show++;
        state->input_show_callback_map.emplace(request, move(completion));
        input_show_pending = true;

        try
        {
            state->service.send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::show_input_ui)}, {get_common_key(common_key_t::window), id}, {get_common_key(common_key_t::rectangle), area}, {get_common_key(common_key_t::enable_virtual_keyboard), capability.virtual_keyboard}, {get_common_key(common_key_t::enable_ime), capability.ime}}, [this, request, id, rectangle, area, capability, explicit_request](const json &response)
            {
                auto callback = state->input_show_callback_map.extract(request);

                if(callback.empty())
                {
                    return;
                }

                input_show_pending = !state->input_show_callback_map.empty();
                auto current = get_window_by_id(id);

                if(((response.value(get_response_key(response_key_t::ok), false) && (state->route_window == id)) && (current && is_interactable(*current))) && !input_hide_pending)
                {
                    input_ui_open = true;
                    input_window = id;
                    input_control = state->window_focus_map[id];
                    state->input_rectangle = area;
                    state->applied_input_capability = capability;
                    state->explicit_input_window = explicit_request ? id : uint64_t{};
                    state->explicit_input_area = explicit_request ? rectangle : rectangle_t{};
                }
                else if(state->route_window == id)
                {
                    input_ui_requested = false;

                    if((!input_hide_pending && explicit_request) && !input_ui_open)
                    {
                        state->explicit_input_window = 0u;
                    }
                }

                if(callback.mapped())
                {
                    callback.mapped()(response);
                }
            });
        }
        catch(...)
        {
            state->input_show_callback_map.erase(request);
            input_show_pending = !state->input_show_callback_map.empty();
            throw;
        }
    }

    rectangle_t ui_runtime::get_input_area_rectangle(const control &item) const
    {
        auto origin = scrollpanel::get_unclipped_rectangle(item);
        auto input = item.get_input_rectangle();
        double left = origin.left + static_cast<double>(input.left);
        double top = origin.top + static_cast<double>(input.top);
        double right = left + static_cast<double>(input.width);
        double bottom = top + static_cast<double>(input.height);
        auto current = &item;

        while(current != nullptr)
        {
            render_rectangle_t clip;

            if(auto surface = dynamic_cast<const window *>(current))
            {
                clip = surface->get_client_rectangle();
            }
            else
            {
                auto bounds = get_absolute_rect(*current);
                clip = {static_cast<double>(bounds.left), static_cast<double>(bounds.top), static_cast<double>(bounds.width), static_cast<double>(bounds.height)};
            }

            left = max(left, clip.left);
            top = max(top, clip.top);
            right = min(right, clip.left + clip.width);
            bottom = min(bottom, clip.top + clip.height);
            current = dynamic_cast<const control *>(current->get_parent());
        }

        uint64_t input_left = convert_to_coordinate(ceil(left));
        uint64_t input_top = convert_to_coordinate(ceil(top));
        uint64_t input_right = convert_to_coordinate(floor(right));
        uint64_t input_bottom = convert_to_coordinate(floor(bottom));
        return rectangle_t{input_left, input_top, input_right - min(input_right, input_left), input_bottom - min(input_bottom, input_top)};
    }

    bool ui_runtime::can_open_input_ui(const control *item)
    {
        auto capability = get_input_capability(item);
        return capability.virtual_keyboard || capability.ime;
    }

    ui_runtime::input_capability_t ui_runtime::get_input_capability(const control *item)
    {
        if(auto view = dynamic_cast<const screen *>(item))
        {
            bool accepts_keyboard = view->get_accept_keyboard();
            return {accepts_keyboard && view->get_enable_virtual_keyboard(), accepts_keyboard && view->get_enable_ime()};
        }

        auto editor = item ? item->get_editor() : nullptr;
        bool editable = editor && !editor->get_read_only();
        return {editable, editable};
    }

    void ui_runtime::sync_input_ui(const screen &item)
    {
        auto selected = state->window_focus_map.find(state->route_window);

        if(!state->input_selector.surface && ((selected != state->window_focus_map.end()) && (get_widget(selected->second).get() == &item)))
        {
            input_ui_requested = can_open_input_ui(&item);
        }

        sync_input_selector();
        sync_input_ui();
        sync_input_bar();
    }

    void ui_runtime::sync_input_ui()
    {
        if(state->input_selector.surface || (!state->service.get_connected() || ((component_session || input_hide_pending) || input_show_pending)))
        {
            return;
        }

        auto found_focus = state->window_focus_map.find(state->route_window);

        if(state->explicit_input_window != 0u)
        {
            auto window = get_window_by_id(state->explicit_input_window);

            if((window && (state->route_window == state->explicit_input_window)) && is_interactable(*window))
            {
                if(!input_ui_open)
                {
                    send_input_ui(*window, state->explicit_input_area, {true, true}, {}, true);
                }

                return;
            }

            state->explicit_input_window = 0u;

            if(input_ui_open)
            {
                hide_input_ui();
            }

            return;
        }

        auto input = get_widget((found_focus == state->window_focus_map.end()) ? uint64_t{} : found_focus->second);
        auto owner = input ? get_owning_window(*input) : nullptr;
        auto capability = get_input_capability(input.get());

        if((((!capability.virtual_keyboard && !capability.ime) || !owner) || owner->get_auxiliary()) || ((state->route_window != get_id(*owner)) || !is_interactable(*input)))
        {
            if(input_ui_open)
            {
                hide_input_ui();
            }

            return;
        }

        auto rectangle = get_input_area_rectangle(*input);

        if((rectangle.width == 0u) || (rectangle.height == 0u))
        {
            if(input_ui_open)
            {
                hide_input_ui();
            }

            return;
        }

        json area{{get_common_key(common_key_t::left), rectangle.left}, {get_common_key(common_key_t::top), rectangle.top}, {get_common_key(common_key_t::width), rectangle.width}, {get_common_key(common_key_t::height), rectangle.height}};

        if(input_ui_requested && ((!input_ui_open || (state->input_rectangle != area)) || ((input_control != get_id(*input)) || (state->applied_input_capability != capability))))
        {
            send_input_ui(*owner, rectangle, capability, [this, id = get_id(*owner), capability](const json &response)
            {
                if(state->route_window != id)
                {
                    return;
                }

                if(response.value(get_response_key(response_key_t::ok), false))
                {
                    sync_input_ui();
                }
                else if(!input_hide_pending)
                {
                    auto current = get_widget(state->window_focus_map[id]);

                    if(get_input_capability(current.get()) != capability)
                    {
                        input_ui_requested = can_open_input_ui(current.get());
                        sync_input_ui();
                    }
                }

                sync_input_bar();
            });
        }
    }

    void ui_runtime::process_message(const json &message)
    {
        dispatch_message(message);

        if(state->service.get_connected())
        {
            flush_window_list();
        }
    }

    void ui_runtime::dispatch_message(const json &message)
    {
        if(parse_message_type_key(message.value(get_common_key(common_key_t::message_type), string())) != message_type_key_t::event)
        {
            return;
        }

        auto type = parse_event_type_key(message.value(get_common_key(common_key_t::event_type), string()));

        if(!type || input_provider::wire::dispatch_event(message, *type))
        {
            return;
        }

        if((type == event_type_key_t::global_pointer_down) || (type == event_type_key_t::global_pointer_up))
        {
            global_pointer_event_args_t event;
            event.hand = convert_str_to_u32str(message.at(get_common_key(common_key_t::hand)).get<string>());
            event.button = convert_str_to_u32str(message.at(get_common_key(common_key_t::button)).get<string>());
            event.timestamp_ms = message.at(get_common_key(common_key_t::timestamp_ms)).get<uint64_t>();
            vector<uint64_t> target_list;

            for(const auto &[id, item] : object_map)
            {
                if(dynamic_cast<window *>(item.get()) != nullptr)
                {
                    target_list.push_back(id);
                }
            }

            for(uint64_t id : target_list)
            {
                if(auto target = get_window_by_id(id); (target && !target->get_disposed()) && !target->get_closed())
                {
                    auto value = event;
                    auto &handler = ((*type) == event_type_key_t::global_pointer_down) ? target->on_global_pointer_down : target->on_global_pointer_up;
                    handler.call(*target, value);
                }
            }

            return;
        }

        if(type == event_type_key_t::tracking)
        {
            auto decode_pose = [](const json &value)
            {
                auto position = decode_vec3(value.at(get_common_key(common_key_t::position)), U"position");
                const auto &rotation = value.at(get_common_key(common_key_t::rotation));
                return pose_t{position, quat_t{rotation.at(0u).get<double>(), rotation.at(1u).get<double>(), rotation.at(2u).get<double>(), rotation.at(3u).get<double>()}.get_normalized()};
            };

            unordered_map<uint64_t, set<reference_object_t>> available_mode_map;

            for(auto id : window_list)
            {
                if(auto item = get_window_by_id(id); item && item->tracking_popup_open)
                {
                    available_mode_map.emplace(id, item->get_available_tracking_mode_set());
                }
            }

            world_origin = decode_pose(message.at(get_common_key(common_key_t::world_origin)));
            frame_map[WORLD_FRAME_NAME] = pose_t{};
            reference_pose_map.clear();
            const auto &value_list = message.at(get_common_key(common_key_t::frame_map));

            for(const auto &name : {HEAD_FRAME_NAME, BODY_FRAME_NAME, LEFT_HAND_NAME, RIGHT_HAND_NAME})
            {
                auto found = value_list.find(convert_u32str_to_str(name));
                frame_map[name] = ((found != value_list.end()) && !found->is_null()) ? optional<pose_t>(decode_pose(*found)) : nullopt;
            }

            has_tracking = true;
            auto copy = window_list;

            for(auto id : copy)
            {
                auto surface = state->surface_map.find(id);

                if((surface != state->surface_map.end()) && surface->second.submitted)
                {
                    reference_pose_map.emplace(id, nullopt);
                }
            }

            auto reference_map = message.find(get_common_key(common_key_t::reference_map));

            if((reference_map != message.end()) && reference_map->is_object())
            {
                for(auto iterator = reference_map->begin();iterator != reference_map->end();iterator++)
                {
                    auto item = get_window_by_id(stoull(iterator.key()));

                    if(item && !iterator->is_null())
                    {
                        reference_pose_map.insert_or_assign(get_id(*item), decode_pose(*iterator));
                    }
                }
            }

            for(auto id : copy)
            {
                auto item = get_window_by_id(id);

                if((!item || !item->loaded) || !item->get_visible())
                {
                    continue;
                }

                if(auto previous = available_mode_map.find(id); (previous != available_mode_map.end()) && (previous->second != item->get_available_tracking_mode_set()))
                {
                    notify_changed(*item);
                }

                bool tracked = get_reference(*item).has_value();

                if(tracked != item->tracked)
                {
                    item->tracked = tracked;

                    if(!tracked)
                    {
                        cancel_window(id);
                    }

                    auto &handler_list = tracked ? item->on_tracking_restored : item->on_tracking_lost;
                    emit_event(*item, control_input_type_t::none, handler_list);
                }
            }

            return;
        }

        if(type == event_type_key_t::screen_state)
        {
            uint64_t id = message.value(get_common_key(common_key_t::window), uint64_t{});
            auto owner = get_window_by_id(id);

            if((owner && !owner->get_closed()) && !owner->get_disposed())
            {
                uint64_t screen_id = message.at(get_common_key(common_key_t::screen_id)).get<uint64_t>();
                bool available = message.at(get_common_key(common_key_t::available)).get<bool>();
                uint64_t width = message.value(get_common_key(common_key_t::width), uint64_t{});
                uint64_t height = message.value(get_common_key(common_key_t::height), uint64_t{});
                double capture_rate = message.at(get_common_key(common_key_t::capture_frame_rate)).get<double>();
                double render_rate = message.at(get_common_key(common_key_t::render_frame_rate)).get<double>();
                REQUIRE((isfinite(capture_rate) && (capture_rate >= 0.0)) && (isfinite(render_rate) && (render_rate >= 0.0)), error_key_t::number_required);
                vector<uint64_t> target_id_list;

                for(control *child : get_descendant_list(*owner))
                {
                    auto target = dynamic_cast<screen *>(child);

                    if((target != nullptr) && (target->get_screen_id() == screen_id))
                    {
                        target_id_list.push_back(target->get_id());
                    }
                }

                for(uint64_t target_id : target_id_list)
                {
                    auto target = dynamic_pointer_cast<screen>(get_widget(target_id));

                    if(((target && (target->get_screen_id() == screen_id)) && target->get_visible()) && (get_owning_window(*target) == owner))
                    {
                        target->update_capture_state(available, width, height, capture_rate, render_rate);
                    }
                }
            }

            return;
        }

        if(type == event_type_key_t::render_error)
        {
            uint64_t id = message.value(get_common_key(common_key_t::window), uint64_t{});
            auto item = get_window_by_id(id);

            if((!item || item->get_closed()) || item->get_disposed())
            {
                return;
            }

            auto surface = state->surface_map.find(id);

            if(surface == state->surface_map.end())
            {
                return;
            }

            uint64_t revision = surface->second.revision;

            if(surface->second.failed_revision != revision)
            {
                surface->second.failed_revision = revision;
                emit_event(*item, control_input_type_t::none, item->on_render_failed, message);
            }

            return;
        }

        if(type == event_type_key_t::pointer)
        {
            auto hand_type = parse_reference_type_key(message.value(get_common_key(common_key_t::hand), string(get_reference_type_key(reference_type_key_t::right))));

            if((hand_type != reference_type_key_t::left) && (hand_type != reference_type_key_t::right))
            {
                return;
            }

            const auto &hand = (hand_type == reference_type_key_t::left) ? LEFT_HAND_NAME : RIGHT_HAND_NAME;

            if(message.value(get_common_key(common_key_t::lost), false))
            {
                handle_pointer_lost(hand);
                return;
            }

            auto item = get_window_by_id(message.at(get_common_key(common_key_t::window)).get<uint64_t>());

            if(!item || item->get_closed())
            {
                return;
            }

            auto origin = decode_vec3(message.at(get_common_key(common_key_t::origin)), U"origin");
            auto direction = decode_vec3(message.at(get_common_key(common_key_t::direction)), U"direction");
            const auto &rotation = message.at(get_common_key(common_key_t::rotation));
            quat_t orientation{rotation.at(0u).get<double>(), rotation.at(1u).get<double>(), rotation.at(2u).get<double>(), rotation.at(3u).get<double>()};
            auto position = decode_vec3(message.at(get_common_key(common_key_t::world_position)), U"world_position");
            const auto &angle_list = message.at(get_common_key(common_key_t::world_rotation));
            pose_t center{position, quat_t{angle_list.at(0u).get<double>(), angle_list.at(1u).get<double>(), angle_list.at(2u).get<double>(), angle_list.at(3u).get<double>()}};
            pose_t offset{{item->get_physical_width() * 0.5, -item->get_physical_height() * 0.5, 0.0}, {}};
            pose_t local{item->get_position(), item->orientation};

            if(!has_tracking)
            {
                reference_pose_map[get_id(*item)] = (center * offset.get_inverse()) * local.get_inverse();
            }

            auto hit = get_target_at(*item, message.at(get_common_key(common_key_t::left)).get<double>(), message.at(get_common_key(common_key_t::top)).get<double>());
            hit.distance = message.at(get_common_key(common_key_t::distance)).get<double>();
            implementation::controller_input_state_t input;
            input.trigger = message.value(get_common_key(common_key_t::trigger), false);
            input.grip = message.value(get_common_key(common_key_t::grip), false);
            input.primary = message.value(get_common_key(common_key_t::primary), false);
            input.secondary = message.value(get_common_key(common_key_t::secondary), false);
            auto joystick = message.value(get_common_key(common_key_t::joystick), json::object());
            input.joystick_x = static_cast<uint64_t>(clamp(joystick.value(get_common_key(common_key_t::x), implementation::controller_input_state_t::JOYSTICK_NEUTRAL), int64_t{0}, implementation::controller_input_state_t::JOYSTICK_MAXIMUM));
            input.joystick_y = static_cast<uint64_t>(clamp(joystick.value(get_common_key(common_key_t::y), implementation::controller_input_state_t::JOYSTICK_NEUTRAL), int64_t{0}, implementation::controller_input_state_t::JOYSTICK_MAXIMUM));
            input.wheel_managed = message.contains("scroll");
            input.joystick_pressed = joystick.value(get_common_key(common_key_t::pressed), false);
            auto previous_input = state->controller_input_map.find(hand);
            bool input_changed = (previous_input == state->controller_input_map.end()) || (previous_input->second != input);
            state->controller_input_map.insert_or_assign(hand, input);
            auto capture = pointer_map.at(hand).capture;
            update_pointer(hand, origin, direction, input.trigger, orientation, hit, input.grip);

            if(input_changed)
            {
                const auto &pointer = pointer_map.at(hand);

                if(pointer.capture)
                {
                    capture = pointer.capture;
                }

                auto source = capture ? get_widget(capture->control ? capture->control : capture->window) : (!hit.blocked ? get_widget(hit.control ? hit.control : hit.window) : nullptr);

                if(source && is_interactable(*source))
                {
                    emit_event(*source, control_input_type_t::controller_input, source->on_controller_input, {{"hand", convert_u32str_to_str(hand)}, {"trigger", input.trigger}, {"grip", input.grip}, {"joystick_x", input.joystick_x}, {"joystick_y", input.joystick_y}, {"joystick_pressed", input.joystick_pressed}, {"primary", input.primary}, {"secondary", input.secondary}});
                }
            }

            if(input.wheel_managed)
            {
                handle_pointer_scroll(hand, message.at("scroll").get<int32_t>());
            }

            return;
        }

        if(type == event_type_key_t::input_ui_state)
        {
            uint64_t id = message.value(get_common_key(common_key_t::window), uint64_t{});

            if(id == state->route_window)
            {
                state->menu_alt_candidate = false;
                bool physical = message.value(get_common_key(common_key_t::physical), state->physical_keyboard);
                bool open = message.contains(get_common_key(common_key_t::rectangle)) && !message.at(get_common_key(common_key_t::rectangle)).is_null();

                if((physical != state->physical_keyboard) || ((input_ui_open && !open) && !physical))
                {
                    set_menu_alt_window(0u);
                    state->key_modifier.reset();
                }

                state->physical_keyboard = physical;
                input_ui_open = open;

                if(!open && !input_hide_pending)
                {
                    state->explicit_input_window = 0u;
                }

                if(!input_hide_pending && !input_show_pending)
                {
                    input_ui_requested = open;
                }

                input_window = input_ui_open ? id : uint64_t{};
                input_control = input_ui_open ? state->window_focus_map[id] : uint64_t{};
                state->input_rectangle = message.value(get_common_key(common_key_t::rectangle), json(nullptr));
                state->applied_input_capability = open ? input_capability_t{message.value(get_common_key(common_key_t::enable_virtual_keyboard), true), message.value(get_common_key(common_key_t::enable_ime), true)} : input_capability_t{};

                if(message.contains(get_common_key(common_key_t::provider_list)))
                {
                    update_input_bar_provider_list(message.at(get_common_key(common_key_t::provider_list)));
                }

                sync_input_bar();
            }

            return;
        }

        uint64_t id = message.value(get_common_key(common_key_t::window), uint64_t{});
        auto owner = get_window_by_id(id);

        if((!owner || owner->get_auxiliary()) || (owner->get_closed() || owner->get_disposed()))
        {
            return;
        }

        if(type == event_type_key_t::window_visibility)
        {
            owner->set_visible(message.at(get_common_key(common_key_t::visible)).get<bool>());
            return;
        }

        if(type == event_type_key_t::window_close)
        {
            close(owner, dialog_result_t::cancel, U"application_manager", false);
            return;
        }

        if(type == event_type_key_t::focus_out)
        {
            if(state->route_window == id)
            {
                set_menu_alt_window(0u);
                state->route_window = 0u;
                state->explicit_input_window = 0u;
                state->key_modifier = {};
                input_ui_open = false;
                input_show_pending = false;
                input_ui_requested = false;
                sync_input_bar();
                input_control = 0u;
                input_window = 0u;
                pending_focus.reset();
                focus_barrier = false;
                state->pending_window_focus_map.erase(id);
                state->window_focus_barrier_set.erase(id);
                auto selected = get_widget(focus);
                auto selector = state->input_selector.surface;
                bool selecting_input = ((selector && (state->input_selector.owner == id)) && selector->dialog) && (get_blocking_dialog(*owner) == selector);

                if(!selecting_input)
                {
                    apply_window_focus(id, 0u, !selected || (get_owning_window(*selected) == owner));
                }

                if(active == id)
                {
                    activate(0u);
                }
            }

            return;
        }

        if(type == event_type_key_t::focus_in)
        {
            if(!is_interactable(*owner))
            {
                auto dialog = get_blocking_dialog(*owner);

                while(dialog)
                {
                    auto nested = get_blocking_dialog(*dialog);

                    if(!nested)
                    {
                        break;
                    }

                    dialog = nested;
                }

                if(dialog && is_interactable(*dialog))
                {
                    activate(get_id(*dialog));
                }

                notify_changed(*owner);
                return;
            }

            if(state->route_window != id)
            {
                set_menu_alt_window(0u);
                state->key_modifier = {};
                input_ui_open = false;
                input_show_pending = false;
                input_ui_requested = false;
                sync_input_bar();
                input_control = 0u;
                input_window = 0u;
                pending_focus.reset();
            }

            state->route_window = id;
            auto selected = get_widget(state->window_focus_map[id]);
            uint64_t target = (((selected && (get_owning_window(*selected) == owner)) && is_interactable(*selected)) && selected->is_focusable()) ? get_id(*selected) : uint64_t{};
            apply_window_focus(id, target, true);
            activate(id);
            sync_input_ui();
            return;
        }

        if((id != state->route_window) || !is_interactable(*owner))
        {
            return;
        }

        auto input = get_widget(state->window_focus_map[id]);

        if(input && (get_owning_window(*input) != owner))
        {
            return;
        }

        auto key = convert_str_to_u32str(message.value(get_common_key(common_key_t::key), string()));
        auto text = convert_str_to_u32str(message.value(get_common_key(common_key_t::text), string()));
        bool shift = message.value(get_common_key(common_key_t::shift), false);
        bool ctrl = message.value(get_common_key(common_key_t::ctrl), false);
        bool alt = message.value(get_common_key(common_key_t::alt), false);
        bool meta = message.value(get_common_key(common_key_t::meta), false);
        uint64_t previous_window = state->dispatch_window;
        state->dispatch_window = id;

        try
        {
            if(type == event_type_key_t::key_down)
            {
                handle_key_input(key, shift, ctrl, (input_ui_open && state->applied_input_capability.ime) ? u32string{} : text, alt, meta);
            }
            else if(type == event_type_key_t::key_up)
            {
                handle_key_up(key, shift, ctrl, alt, meta, message.value(get_common_key(common_key_t::alt_tap), false));
            }
            else if((type == event_type_key_t::ime_submit) && input)
            {
                state->menu_alt_candidate = false;
                input_text(text);
            }
        }
        catch(...)
        {
            state->dispatch_window = previous_window;
            throw;
        }

        state->dispatch_window = previous_window;
    }

    void ui_runtime::begin_dialog(window &item, window *owner)
    {
        REQUIRE(!item.closed && (!item.dialog && !item.get_visible()), error_key_t::invalid_dialog_owner);

        if(owner)
        {
            REQUIRE(object_record_map.contains(owner), error_key_t::client_mismatch);
            REQUIRE((&item != owner) && is_interactable(*owner), error_key_t::invalid_dialog_owner);
        }

        item.dialog_result = dialog_result_t::none;
        item.owner = owner ? get_id(*owner) : 0u;
        item.dialog = true;
        item.show();

        if(item.closed || (!item.get_visible() || !item.dialog))
        {
            return;
        }

        auto window_id_list = window_list;

        for(auto id : window_id_list)
        {
            if(auto other = get_window_by_id(id); other && is_blocked(*other))
            {
                cancel_window(id);
                notify_changed(*other);
            }
        }

        if(is_interactable(item))
        {
            activate(get_id(item));
        }
    }

    dialog_result_t ui_runtime::show_dialog(window &item, window *owner)
    {
        REQUIRE(!item.dialog, error_key_t::invalid_dialog_owner);
        REQUIRE(!state->flushing, error_key_t::operation_failed, "dialog_wait_during_render");
        constexpr chrono::seconds OWNERLESS_TRACKING_TIMEOUT{15};
        auto deadline = chrono::steady_clock::now() + OWNERLESS_TRACKING_TIMEOUT;

        try
        {
            begin_dialog(item, owner);

            while(item.dialog && !stopped)
            {
                pump_message_list();

                if(!item.dialog || stopped)
                {
                    break;
                }

                tick(0.0);

                if(item.dialog && !stopped)
                {
                    flush_window_list();

                    if(item.dialog && !stopped)
                    {
                        REQUIRE((owner || item.startup_position_applied) || (chrono::steady_clock::now() < deadline), error_key_t::reference_not_tracked);
                        wait_for_activity(nullopt);
                    }
                }
            }

            if(!item.closed && !item.get_disposed())
            {
                item.close(true);
            }
        }
        catch(...)
        {
            auto error = current_exception();

            if(item.dialog)
            {
                try
                {
                    item.close(true);
                }
                catch(...)
                {
                    finish_dialog(item, dialog_result_t::cancel);
                }
            }

            rethrow_exception(error);
        }

        return item.get_dialog_result();
    }

    void ui_runtime::apply_startup_result(const json &value)
    {
        if(value.is_null())
        {
            return;
        }

        REQUIRE(value.is_object(), error_key_t::property_type_mismatch, "present.value");
        REQUIRE(value.contains(get_common_key(common_key_t::window_list)), error_key_t::property_type_mismatch, "present.value.window_list");
        const auto &placement_list = value.at(get_common_key(common_key_t::window_list));
        REQUIRE(placement_list.is_array(), error_key_t::property_type_mismatch, "present.value.window_list");
        unordered_set<uint64_t> window_id_set;

        for(const auto &placement : placement_list)
        {
            REQUIRE(placement.is_object(), error_key_t::property_type_mismatch, "present.value.window_list");

            for(common_key_t key : {common_key_t::window, common_key_t::position, common_key_t::rotation})
            {
                REQUIRE(placement.contains(get_common_key(key)), error_key_t::property_type_mismatch, string(get_common_key(key)));
            }

            const auto &window_id = placement.at(get_common_key(common_key_t::window));
            REQUIRE(window_id.is_number_unsigned() || (window_id.is_number_integer() && (window_id.get<int64_t>() >= int64_t{0})), error_key_t::unsigned_integer_required, string(get_common_key(common_key_t::window)));
            uint64_t id = window_id.get<uint64_t>();
            REQUIRE(window_id_set.insert(id).second, error_key_t::property_type_mismatch, "present.value.window");
            vec3_t position = decode_vec3(placement.at(get_common_key(common_key_t::position)), convert_str_to_u32str(string(get_common_key(common_key_t::position))));
            vec3_t rotation = decode_vec3(placement.at(get_common_key(common_key_t::rotation)), convert_str_to_u32str(string(get_common_key(common_key_t::rotation))));
            auto item = get_window_by_id(id);
            auto found = state->surface_map.find(id);

            if(((!item || item->get_closed()) || item->get_disposed()) || (found == state->surface_map.end()))
            {
                continue;
            }

            auto &metadata = found->second.metadata;
            const bool APPLY = ((encode_vec3(item->get_position()) == metadata.at(get_common_key(common_key_t::position))) && (encode_vec3(item->get_rotation()) == metadata.at(get_common_key(common_key_t::rotation)))) && (convert_u32str_to_str(get_reference_object_name(item->get_reference_object())) == metadata.at(get_common_key(common_key_t::reference)).get_ref<const string &>());

            const bool CAPTURED = ranges::any_of(pointer_map, [id](const auto &entry)
            {
                return entry.second.capture && (entry.second.capture->window == id);
            });

            auto current_anchor = (!APPLY && CAPTURED) ? get_anchor(*item) : optional<pose_t>{};
            metadata[get_common_key(common_key_t::position)] = encode_vec3(position);
            metadata[get_common_key(common_key_t::rotation)] = encode_vec3(rotation);
            clear_reference_pose(*item);

            if(APPLY)
            {
                change_transform(*item, pose_t{position, quat_t::create_from_euler(rotation)}, U"startup_position");
            }
            else if(current_anchor)
            {
                if(auto reference = get_reference(*item))
                {
                    change_transform(*item, reference->get_inverse() * (*current_anchor), U"startup_position");
                }
            }
        }
    }

    void ui_runtime::flush_window_list()
    {
        if(state->flushing || state->present_inflight)
        {
            return;
        }

        auto finish_flush = [](bool *flag) noexcept
        {
            *flag = false;
        };

        state->flushing = true;
        unique_ptr<bool, decltype(finish_flush)> flush_guard(&state->flushing, finish_flush);

        if(!get_has_window() && state->surface_map.empty())
        {
            return;
        }

        state->service.open();

        if(!has_tracking && !state->initial_tracking_requested)
        {
            state->initial_tracking_requested = true;
            state->service.send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_list)}});
        }

        json submitted = json::array();
        unordered_map<uint64_t, implementation::surface_record_t> surface_update_map;
        unordered_map<uint64_t, json> metadata_update_map;
        auto now = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count();
        bool blink = ((now / CARET_BLINK_INTERVAL_MILLISECOND) % int64_t{2}) != 0;
        bool isolated = false;

        do
        {
            isolated = false;
            auto copy = window_list;

            while(!state->present_retry_list.empty())
            {
                uint64_t id = state->present_retry_list.front();
                state->present_retry_list.pop_front();
                auto item = get_window_by_id(id);

                if(item && !item->get_closed())
                {
                    copy = {id};
                    isolated = true;
                    break;
                }
            }

            for(auto id : copy)
            {
                auto item = get_window_by_id(id);

                if((!item || item->get_closed()) || !item->loaded)
                {
                    continue;
                }

                if(!apply_startup_position(*item))
                {
                    continue;
                }

                REQUIRE(!(component_session || component_registration_pending) || item->get_auxiliary(), error_key_t::invalid_input_provider_role);
                auto &previous = state->surface_map[id];
                uint64_t revision = get_revision(*item);
                bool active_window = active == id;
                bool blocked = is_blocked(*item);
                auto focused = get_widget(focus);
                auto owner = focused ? get_owning_window(*focused) : nullptr;
                auto focused_editor = focused ? focused->get_editor() : nullptr;
                bool caret = (focused_editor && (owner && (get_id(*owner) == id))) ? blink : false;
                const auto &reference = item->get_reference_object();
                auto reference_name = get_reference_object_name(reference);
                auto surface = item->get_surface_rectangle();
                json metadata{{get_common_key(common_key_t::width), surface.width}, {get_common_key(common_key_t::height), surface.height}, {get_common_key(common_key_t::physical_scale), item->get_physical_scale()}, {get_common_key(common_key_t::curvature), item->get_curvature()}, {get_common_key(common_key_t::visible), item->get_visible()}, {get_common_key(common_key_t::enabled), item->get_enabled() && !blocked}, {get_common_key(common_key_t::auxiliary), item->get_auxiliary()}, {get_common_key(common_key_t::name), convert_u32str_to_str(item->get_name())}, {get_common_key(common_key_t::title), convert_u32str_to_str(item->get_title())}, {get_common_key(common_key_t::position), encode_vec3(item->get_position())}, {get_common_key(common_key_t::rotation), encode_vec3(item->get_rotation())}, {get_common_key(common_key_t::reference), convert_u32str_to_str(reference_name)}};
                json metadata_delta = json::object();

                for(auto iterator = metadata.begin();iterator != metadata.end();iterator++)
                {
                    if((!previous.metadata.is_object() || !previous.metadata.contains(iterator.key())) || (previous.metadata.at(iterator.key()) != iterator.value()))
                    {
                        metadata_delta[iterator.key()] = iterator.value();
                    }
                }

                if(!previous.submitted && !item->get_auxiliary())
                {
                    metadata_delta[get_common_key(common_key_t::startup_position)] = string(magic_enum::enum_name(item->get_startup_position()));

                    if(item->get_startup_position() == startup_position_t::center)
                    {
                        uint64_t owner_id = item->dialog ? item->owner : item->startup_owner;
                        auto startup_owner = get_window_by_id(owner_id);
                        metadata_delta[get_common_key(common_key_t::startup_owner)] = ((startup_owner && startup_owner->get_loaded()) && (!startup_owner->get_closed() && !startup_owner->get_disposed())) ? owner_id : uint64_t{0u};
                    }
                }

                if(previous.metadata.is_object() && (previous.metadata.value(get_common_key(common_key_t::auxiliary), false) != item->get_auxiliary()))
                {
                    metadata_delta[get_common_key(common_key_t::reference)] = metadata.at(get_common_key(common_key_t::reference));
                }

                bool redraw = (((previous.revision != revision) || (previous.active != active_window)) || (previous.blocked != blocked)) || (previous.blink != caret);

                if(!redraw && (previous.metadata == metadata))
                {
                    continue;
                }

                if(!redraw)
                {
                    if(previous.failed_metadata != metadata)
                    {
                        submitted.push_back({{get_common_key(common_key_t::window), id}, {get_request_key(request_key_t::metadata), metadata_delta}});
                        metadata_update_map.emplace(id, std::move(metadata));
                    }

                    continue;
                }

                if((previous.failed_revision == revision) && (previous.failed_metadata.is_null() || (previous.failed_metadata == metadata)))
                {
                    continue;
                }

                try
                {
                    command_renderer renderer(*this, *item, caret);
                    auto rendered = renderer.get_node_list();

                    if(item->get_closed() || !state->surface_map.contains(id))
                    {
                        continue;
                    }

                    auto &current = state->surface_map.at(id);
                    implementation::surface_record_t next;
                    next.submitted = current.submitted;
                    next.revision = revision;
                    next.metadata = metadata;
                    next.active = active_window;
                    next.blocked = blocked;
                    next.blink = caret;
                    json node_list = json::array();

                    for(auto &node : rendered)
                    {
                        next.order.push_back(node.id);

                        if(!current.node_map.contains(node.id) || (current.node_map.at(node.id) != node.command_list))
                        {
                            node_list.push_back({{get_request_key(request_key_t::node), node.id}, {get_request_key(request_key_t::command_list), node.command_list}});
                        }

                        next.node_map.emplace(node.id, move(node.command_list));
                    }

                    if((node_list.empty() && metadata_delta.empty()) && (next.order == current.order))
                    {
                        current = move(next);
                        continue;
                    }

                    json update{{get_common_key(common_key_t::window), id}, {get_request_key(request_key_t::node_list), node_list}};

                    if(!metadata_delta.empty())
                    {
                        update[get_request_key(request_key_t::metadata)] = metadata_delta;
                    }

                    if(next.order != current.order)
                    {
                        update[get_request_key(request_key_t::order)] = next.order;
                    }

                    submitted.push_back(move(update));
                    surface_update_map.emplace(id, move(next));
                }
                catch(const exception &error)
                {
                    state->surface_map[id].failed_revision = revision;
                    state->surface_map[id].failed_metadata = metadata;
                    emit_event(*item, control_input_type_t::none, item->on_render_failed, {{get_common_key(common_key_t::message), error.what()}});
                }
            }

            for(auto iterator = submitted.begin();iterator != submitted.end();)
            {
                uint64_t id = iterator->at(get_common_key(common_key_t::window)).get<uint64_t>();
                auto item = get_window_by_id(id);

                if(!item || item->get_closed())
                {
                    surface_update_map.erase(id);
                    metadata_update_map.erase(id);
                    iterator = submitted.erase(iterator);
                }
                else
                {
                    iterator++;
                }
            }
        }
        while(submitted.empty() && isolated);

        if(submitted.empty())
        {
            return;
        }

        bool isolate_failure = submitted.size() > 1u;
        state->present_inflight = true;

        try
        {
            state->service.send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::present)}, {get_request_key(request_key_t::window_list), submitted}}, [this, isolate_failure, surface_update_map = move(surface_update_map), metadata_update_map = move(metadata_update_map)](const json &response) mutable
            {
                state->present_inflight = false;
                bool isolate = isolate_failure && !response.value(get_response_key(response_key_t::ok), false);

                if(isolate)
                {
                    unordered_set<uint64_t> queued_set;
                    auto queue_retry = [&](auto &&self, uint64_t id) -> void
                    {
                        if(!queued_set.insert(id).second)
                        {
                            return;
                        }

                        if(auto item = get_window_by_id(id))
                        {
                            uint64_t owner = item->dialog ? item->owner : item->startup_owner;

                            if((owner != 0u) && (metadata_update_map.contains(owner) || surface_update_map.contains(owner)))
                            {
                                self(self, owner);
                            }
                        }

                        state->present_retry_list.push_back(id);
                    };

                    for(const auto &[id, metadata] : metadata_update_map)
                    {
                        queue_retry(queue_retry, id);
                    }

                    for(const auto &[id, next] : surface_update_map)
                    {
                        queue_retry(queue_retry, id);
                    }
                }
                else
                {
                    for(auto &[id, metadata] : metadata_update_map)
                    {
                        auto item = get_window_by_id(id);

                        if(!item || item->get_closed())
                        {
                            continue;
                        }

                        if(response.value(get_response_key(response_key_t::ok), false))
                        {
                            state->surface_map[id].metadata = std::move(metadata);
                            state->surface_map[id].failed_metadata = nullptr;
                        }
                        else
                        {
                            state->surface_map[id].failed_metadata = std::move(metadata);
                            emit_event(*item, control_input_type_t::none, item->on_render_failed, response.value(get_response_key(response_key_t::error), json::object()));
                        }
                    }

                    for(auto &[id, next] : surface_update_map)
                    {
                        auto item = get_window_by_id(id);

                        if(!item || item->get_closed())
                        {
                            if(!next.submitted && response.value(get_response_key(response_key_t::ok), false))
                            {
                                send_request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::surface_close)}, {get_common_key(common_key_t::window), id}});
                            }

                            continue;
                        }

                        if(response.value(get_response_key(response_key_t::ok), false))
                        {
                            next.submitted = true;
                            state->surface_map[id] = move(next);
                        }
                        else
                        {
                            state->surface_map[id].failed_revision = next.revision;
                            state->surface_map[id].failed_metadata = next.metadata;
                            emit_event(*item, control_input_type_t::none, item->on_render_failed, response.value(get_response_key(response_key_t::error), json::object()));
                        }
                    }
                }

                if(response.value(get_response_key(response_key_t::ok), false))
                {
                    apply_startup_result(response.value(get_response_key(response_key_t::value), json(nullptr)));
                }

                flush_window_list();
            });
        }
        catch(...)
        {
            state->present_inflight = false;
            throw;
        }
    }
}