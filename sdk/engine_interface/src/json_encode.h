#pragma once

#include "engine_interface_api.h"
#include <json.hpp>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace wire
{
    ENGINE_INTERFACE_API std::string encode_json(const nlohmann::json &value);
    ENGINE_INTERFACE_API nlohmann::json decode_json(std::string_view text);
    ENGINE_INTERFACE_API uint64_t read_json_unsigned(const nlohmann::json &value, uint64_t maximum = std::numeric_limits<uint64_t>::max());
}