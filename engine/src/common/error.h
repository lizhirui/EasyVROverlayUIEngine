#pragma once

#include "error_diagnostic.h"
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using std::runtime_error;
using std::source_location;
using std::string;
using std::string_view;
using std::vector;

enum class error_key_t
{
    unknown,
    invalid_input_provider_role,
    number_required,
    finite_number_required,
    unsigned_integer_required,
    array_required,
    string_required,
    object_required,
    three_component_required,
    duplicate_property,
    language_pack_unavailable,
    language_pack_object_required,
    language_pack_invalid_json,
    language_value_text_required,
    language_key_unavailable,
    unknown_object,
    unknown_protocol_operation,
    unknown_host_setting,
    size_unsigned_required,
    control_focus_failed,
    positive_rect_required,
    font_family_invalid,
    font_size_invalid,
    physical_scale_invalid,
    curvature_invalid,
    invalid_reference_object,
    startup_placement_invalid,
    invalid_rotation,
    zero_direction,
    invalid_utf8_leading_byte,
    invalid_utf8_continuation_byte,
    truncated_utf8,
    overlong_utf8,
    invalid_utf8_scalar,
    invalid_utf32_scalar,
    truncated_utf16_surrogate,
    invalid_utf16_surrogate,
    invalid_utf16_low_surrogate,
    event_handler_null,
    pause_shortcut_unavailable,
    keyboard_hook_unavailable,
    configuration_read_failed,
    configuration_invalid,
    configuration_write_failed,
    ipc_service_port_invalid,
    access_credential_invalid,
    service_credential_failed,
    certificate_provision_failed,
    tls_operation_failed,
    authentication_failed,
    invalid_session,
    heartbeat_timeout,
    timer_wait_failed,
    executable_location_failed,
    stop_handler_failed,
    service_lock_failed,
    bootstrap_owned,
    bootstrap_publish_failed,
    invalid_frame_length,
    json_object_required,
    invalid_outgoing_frame_size,
    connection_endpoint_inspection,
    socket_owner_table_failed,
    socket_owner_unknown,
    server_socket_failed,
    listener_configuration_failed,
    service_listen_failed,
    service_accept_failed,
    socket_configuration_failed,
    client_process_verification_failed,
    client_process_identity_failed,
    request_id_unsigned_required,
    windows_graphics_call_failed,
    window_render_failed,
    service_already_started,
    service_stopped,
    openvr_initialization_failed,
    steamvr_system_unavailable,
    steamvr_overlay_unavailable,
    steamvr_input_unavailable,
    openvr_overlay_call_failed,
    openvr_input_call_failed,
    invalid_texture_size,
    invalid_texture_pixel_count,
    directwrite_text_range,
    texture_address_range,
    invalid_drawing_radius,
    invalid_drawing_opacity,
    invalid_drawing_path,
    drawing_field_required,
    drawing_boolean_required,
    drawing_thickness_invalid,
    drawing_alignment_invalid,
    drawing_clip_stack_invalid,
    drawing_command_invalid,
    drawing_coordinate_range,
    input_provider_configuration_invalid,
    input_provider_start_failed,
    input_provider_disconnected,
    input_provider_registration_timeout,
    input_provider_exhausted,
    process_launch_failed,
    invalid_base64,
    base64_size_overflow,
    desktop_open_failed,
    screenshot_capture_failed,
    screenshot_capture_timeout,
    clipboard_image_failed,
    count
};

class engine_error : public runtime_error, public error_diagnostic
{
    private:
        error_key_t key;
        vector<string> argument_list;

    public:
        engine_error(error_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current(), string_view condition = {});
        error_key_t get_key() const;
        const vector<string> &get_argument_list() const;
};

string_view get_language_key(error_key_t key);
[[noreturn]] void fail(error_key_t key = error_key_t::unknown, const source_location &location = source_location::current(), string_view expression = {});
void require_condition(bool condition, string_view expression, error_key_t key = error_key_t::unknown, const source_location &location = source_location::current());
[[noreturn]] void fail(error_key_t key, string argument, const source_location &location = source_location::current(), string_view expression = {});
void require_condition(bool condition, string_view expression, error_key_t key, string argument, const source_location &location = source_location::current());
[[noreturn]] void fail(error_key_t key, vector<string> argument_list, const source_location &location = source_location::current(), string_view expression = {});
void require_condition(bool condition, string_view expression, error_key_t key, vector<string> argument_list, const source_location &location = source_location::current());
#ifdef REQUIRE
#undef REQUIRE
#endif
#define REQUIRE(condition, ...) require_condition((condition), #condition __VA_OPT__(, ) __VA_ARGS__)