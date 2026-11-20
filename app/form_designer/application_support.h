#pragma once

#include <easyvrui/common/error.h>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define FORM_DESIGNER_REQUIRE(condition, key, ...)                                                                                     \
    do                                                                                                                                 \
    {                                                                                                                                  \
        if(!(condition))                                                                                                               \
        {                                                                                                                              \
            throw ::easyvrui::engine_error((key), std::vector<std::string>{__VA_ARGS__}, std::source_location::current(), #condition); \
        }                                                                                                                              \
    } while(false)

namespace form_designer_support
{
    std::string encode_base64(std::span<const uint8_t> byte_buffer);
    std::vector<uint8_t> decode_base64(std::string_view text);
    std::u32string convert_str_to_u32str(const std::string &text);
    std::string convert_u32str_to_str(const std::u32string &text);
    std::u32string convert_wstr_to_u32str(const std::wstring &text);
}