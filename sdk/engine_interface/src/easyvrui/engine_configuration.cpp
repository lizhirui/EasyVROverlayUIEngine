#include "engine_configuration.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/serialization/protocol_key.h"
#include "client/connection.h"
#include "core/ui_runtime.h"
#include "serialization/property_encode.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace easyvrui
{
    engine_configuration &engine_configuration::get_current()
    {
        static engine_configuration instance;
        return instance;
    }

    vec3_t engine_configuration::get_laser_position_offset() const
    {
        return decode_vec3(ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::settings_get)}, {get_common_key(common_key_t::name), "laser_position_offset"}}), U"laser_position_offset");
    }

    void engine_configuration::set_laser_position_offset(const vec3_t &value)
    {
        ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::settings_set)}, {get_common_key(common_key_t::name), "laser_position_offset"}, {get_response_key(response_key_t::value), encode_vec3(value)}});
    }

    vec3_t engine_configuration::get_laser_rotation_offset() const
    {
        return decode_vec3(ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::settings_get)}, {get_common_key(common_key_t::name), "laser_rotation_offset"}}), U"laser_rotation_offset");
    }

    void engine_configuration::set_laser_rotation_offset(const vec3_t &value)
    {
        ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::settings_set)}, {get_common_key(common_key_t::name), "laser_rotation_offset"}, {get_response_key(response_key_t::value), encode_vec3(value)}});
    }

    std::vector<provider_info_t> engine_configuration::get_input_provider_list() const
    {
        return decode_input_provider_list(ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_list)}}));
    }

    bool engine_configuration::start_input_provider(uint64_t id)
    {
        return ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_start)}, {get_common_key(common_key_t::provider_id), id}}).get<bool>();
    }

    void engine_configuration::select_input_provider(uint64_t id, std::function<void(const json &)> completion, bool default_provider)
    {
        ui_runtime::get_current().get_connection().send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::input_provider_select)}, {get_common_key(common_key_t::provider_id), id}, {get_request_key(request_key_t::default_provider), default_provider}}, std::move(completion));
    }

    bool engine_configuration::reset_body_center()
    {
        return ui_runtime::get_current().get_connection().request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::body_reset)}}).get<bool>();
    }
}