#pragma once

#include <easyvrui/common/error.h>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define KEYBOARD_LAYOUT_REQUIRE(condition, key, ...)                                                                                   \
    do                                                                                                                                 \
    {                                                                                                                                  \
        if(!(condition))                                                                                                               \
        {                                                                                                                              \
            throw ::easyvrui::engine_error((key), std::vector<std::string>{__VA_ARGS__}, std::source_location::current(), #condition); \
        }                                                                                                                              \
    } while(false)

namespace keyboard_layout_support
{
    std::u32string convert_str_to_u32str(const std::string &text);
    std::string convert_u32str_to_str(const std::u32string &text);
}