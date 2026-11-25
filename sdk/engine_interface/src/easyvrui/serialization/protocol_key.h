#pragma once

#include "engine_interface_api.h"
#include <optional>
#include <string_view>

namespace easyvrui
{
    enum class request_key_t
    {
        client_nonce,
        command_list,
        default_provider,
        event,
        metadata,
        node,
        node_list,
        op,
        order,
        proof,
        role,
        window_list
    };

    ENGINE_INTERFACE_API std::string_view get_request_key(request_key_t value);

    enum class response_key_t
    {
        access_credential,
        error,
        ok,
        port,
        public_key_fingerprint,
        value,
        window_count
    };

    ENGINE_INTERFACE_API std::string_view get_response_key(response_key_t value);

    enum class common_key_t
    {
        application,
        cpu_percent,
        gpu_percent,
        icon_path,
        memory_bytes,
        window_count,
        window_list,
        active,
        action,
        available,
        alt,
        alt_tap,
        argument_list,
        auxiliary,
        ctrl,
        curvature,
        direction,
        distance,
        trigger,
        grip,
        joystick,
        button,
        timestamp_ms,
        x,
        y,
        pressed,
        primary,
        secondary,
        enabled,
        frame_map,
        hand,
        height,
        horizontal,
        id,
        ipc_service_port,
        key,
        language_key,
        left,
        lost,
        message,
        message_type,
        event_type,
        rectangle,
        meta,
        title,
        name,
        origin,
        owner_created,
        owner_process_id,
        physical,
        enable_virtual_keyboard,
        enable_ime,
        physical_scale,
        position,
        process_id,
        reference,
        reference_map,
        rotation,
        scan_code,
        screen_id,
        capture_frame_rate,
        render_frame_rate,
        server_nonce,
        session_id,
        target_session_id,
        session_token,
        shift,
        text,
        top,
        version,
        visible,
        width,
        window,
        world_origin,
        world_position,
        world_rotation,
        column,
        condition,
        diagnostic,
        file,
        function,
        line,
        provider_list,
        state,
        configured,
        executable,
        provider_id,
        language,
        desktop,
        lock_position,
        lock_anchor_x,
        lock_anchor_y,
        startup_position,
        startup_owner,
        steps
    };

    ENGINE_INTERFACE_API std::string_view get_common_key(common_key_t value);

    enum class operation_key_t
    {
        application_list,
        application_terminate,
        body_reset,
        clipboard_get,
        clipboard_set,
        show_input_ui,
        hide_input_ui,
        input_provider_drained,
        input_provider_register,
        input_provider_send,
        ping,
        pointer_capture,
        pointer_release,
        screen_pointer_input,
        screen_keyboard_input,
        present,
        settings_get,
        settings_set,
        surface_close,
        input_provider_list,
        input_provider_start,
        input_provider_select
    };

    ENGINE_INTERFACE_API std::string_view get_operation_key(operation_key_t value);
    ENGINE_INTERFACE_API std::optional<operation_key_t> parse_operation_key(std::string_view value);

    enum class message_type_key_t
    {
        authenticate,
        challenge,
        client_hello,
        heartbeat,
        event,
        request,
        response,
        welcome
    };

    ENGINE_INTERFACE_API std::string_view get_message_type_key(message_type_key_t value);
    ENGINE_INTERFACE_API std::optional<message_type_key_t> parse_message_type_key(std::string_view value);

    enum class event_type_key_t
    {
        focus_in,
        focus_out,
        key_down,
        key_up,
        ime_submit,
        input_drain,
        input_ui_state,
        pointer,
        tracking,
        window_visibility,
        window_close,
        render_error,
        screen_state,
        global_pointer_down,
        global_pointer_up
    };

    ENGINE_INTERFACE_API std::string_view get_event_type_key(event_type_key_t value);
    ENGINE_INTERFACE_API std::optional<event_type_key_t> parse_event_type_key(std::string_view value);

    enum class provider_role_key_t
    {
        ime,
        layout
    };

    ENGINE_INTERFACE_API std::string_view get_provider_role_key(provider_role_key_t value);
    ENGINE_INTERFACE_API std::optional<provider_role_key_t> parse_provider_role_key(std::string_view value);

    enum class reference_type_key_t
    {
        body,
        head,
        left,
        right,
        world
    };

    ENGINE_INTERFACE_API std::string_view get_reference_type_key(reference_type_key_t value);
    ENGINE_INTERFACE_API std::optional<reference_type_key_t> parse_reference_type_key(std::string_view value);

    enum class setting_key_t
    {
        laser_position_offset,
        laser_rotation_offset
    };

    ENGINE_INTERFACE_API std::string_view get_setting_key(setting_key_t value);
}