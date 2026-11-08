#pragma once

#include <json.hpp>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

std::string encode_json(const nlohmann::json &value);
nlohmann::json decode_json(std::string_view text);
uint64_t read_json_unsigned(const nlohmann::json &value, uint64_t maximum = std::numeric_limits<uint64_t>::max());