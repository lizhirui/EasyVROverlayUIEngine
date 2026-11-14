#pragma once

#include "error_diagnostic.h"
#include "engine_interface_api.h"
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace easyvr
{
    using std::runtime_error;
    using std::source_location;
    using std::string;
    using std::string_view;
    using std::vector;

    enum class error_key_t
    {
        unknown,
        owning_thread_required,
        callable_required,
        candidate_string_sequence,
        candidate_index_invalid,
        operation_failed,
        service_disconnected,
        service_request_timeout,
        number_required,
        finite_number_required,
        unsigned_integer_required,
        three_component_required,
        name_invalid,
        duplicate_property,
        unknown_property,
        property_type_mismatch,
        duplicate_control_name,
        duplicate_tabpage_name,
        event_data_object_required,
        object_disposed,
        window_activation_failed,
        control_focus_failed,
        client_mismatch,
        control_has_parent,
        cyclic_control_hierarchy,
        cyclic_reference_object,
        cyclic_json_container,
        control_not_in_container,
        child_text_unsupported,
        item_not_in_collection,
        item_index_out_of_range,
        selected_item_index_out_of_range,
        selected_tab_index_out_of_range,
        positive_rect_required,
        positive_row_height_required,
        positive_tab_size_required,
        font_family_invalid,
        font_size_invalid,
        title_font_family_invalid,
        title_font_size_invalid,
        tab_font_family_invalid,
        tab_font_size_invalid,
        physical_scale_invalid,
        curvature_invalid,
        position_invalid,
        rotation_invalid,
        combobox_item_required,
        invalid_dialog_owner,
        invalid_reference_object_type,
        reference_not_tracked,
        unknown_reference_object,
        invalid_reference_owner,
        control_required,
        tabpage_required,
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
        window_render_failed,
        service_stopped,
        window_closing,
        window_closed,
        invalid_drawing_coordinate,
        invalid_drawing_radius,
        invalid_drawing_thickness,
        invalid_drawing_opacity,
        invalid_drawing_rectangle,
        invalid_drawing_image,
        drawing_image_size_overflow,
        invalid_drawing_path,
        invalid_input_provider_role,
        language_pack_unavailable,
        language_pack_object_required,
        language_value_text_required,
        language_key_unavailable,
        invalid_base64,
        base64_size_overflow,
        desktop_open_failed,
        grid_value_required,
        grid_boolean_required,
        grid_integer_required,
        grid_finite_number_required,
        grid_cell_type_mismatch,
        grid_provider_read_only,
        grid_value_rejected,
        grid_value_type_required,
        grid_write_result_invalid,
        process_launch_failed,
        count
    };

    class engine_error : public error_diagnostic, public runtime_error
    {
        private:
            error_key_t key;
            vector<string> argument_list;
            friend class language_pack;

            engine_error(error_key_t key, vector<string> argument_list, const source_location &location, string_view condition, bool localize);

        public:
            ENGINE_INTERFACE_API engine_error(error_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current(), string_view condition = {});
            ENGINE_INTERFACE_API error_key_t get_key() const;
            ENGINE_INTERFACE_API const vector<string> &get_argument_list() const;
    };

    ENGINE_INTERFACE_API string_view get_language_key(error_key_t key);
    [[noreturn]] ENGINE_INTERFACE_API void fail(error_key_t key, const source_location &location = source_location::current(), string_view condition = {});
    ENGINE_INTERFACE_API void require_condition(bool condition, string_view expression, error_key_t key = error_key_t::unknown, const source_location &location = source_location::current());
    [[noreturn]] ENGINE_INTERFACE_API void fail(error_key_t key, string argument, const source_location &location = source_location::current(), string_view condition = {});
    ENGINE_INTERFACE_API void require_condition(bool condition, string_view expression, error_key_t key, string argument, const source_location &location = source_location::current());
    [[noreturn]] ENGINE_INTERFACE_API void fail(error_key_t key, vector<string> argument_list, const source_location &location = source_location::current(), string_view condition = {});
    ENGINE_INTERFACE_API void require_condition(bool condition, string_view expression, error_key_t key, vector<string> argument_list, const source_location &location = source_location::current());
}

#undef REQUIRE
#define REQUIRE(condition, ...) require_condition((condition), #condition __VA_OPT__(, ) __VA_ARGS__)