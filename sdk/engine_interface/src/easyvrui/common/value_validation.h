#pragma once

#include <cstdint>
#include <string>

namespace easyvrui
{
    uint64_t convert_to_coordinate(double value);
    void validate_name(const std::u32string &name);
}