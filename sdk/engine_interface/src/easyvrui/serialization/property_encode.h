#pragma once

#include "engine_interface_api.h"
#include "easyvrui/serialization/wire_value.h"
#include "control/property.h"
#include "common/text_encoding.h"
#include "common/value.h"
#include "geometry/vec3.h"
#include "input/input_provider.h"
#include <string>
#include <string_view>
#include <vector>

namespace easyvrui
{
    ENGINE_INTERFACE_API std::string encode_wire_property_name(std::u32string_view name);
    ENGINE_INTERFACE_API std::u32string decode_wire_property_name(std::string_view name);
    ENGINE_INTERFACE_API json encode_property_value(const property_value &value);
    ENGINE_INTERFACE_API json encode_property_container(const property_container &property_table);
    ENGINE_INTERFACE_API json encode_vec3(const vec3_t &value);
    ENGINE_INTERFACE_API property_container decode_event_property_container(const json &value);
    ENGINE_INTERFACE_API std::vector<provider_info_t> decode_input_provider_list(const json &value);
    ENGINE_INTERFACE_API vec3_t decode_vec3(const json &value, const u32string &key);
}