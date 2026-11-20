#pragma once

#include "easyvrui/common/value.h"
#include "easyvrui/serialization/wire_value.h"
#include <string>

namespace easyvrui
{
    ENGINE_INTERFACE_API std::string encode_json(const json &value);
    ENGINE_INTERFACE_API double read_number(const json &value, const std::string &field);
}