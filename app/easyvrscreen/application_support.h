#pragma once

#include <easyvrui/common/error.h>
#include <filesystem>
#include <source_location>
#include <string>
#include <vector>

#define EASYVRSCREEN_REQUIRE(condition, key, ...)                                                                                      \
    do                                                                                                                                 \
    {                                                                                                                                  \
        if(!(condition))                                                                                                               \
        {                                                                                                                              \
            throw ::easyvrui::engine_error((key), std::vector<std::string>{__VA_ARGS__}, std::source_location::current(), #condition); \
        }                                                                                                                              \
    } while(false)

namespace screen_support
{
    std::u32string convert_str_to_u32str(const std::string &text);
    std::string convert_u32str_to_str(const std::u32string &text);
    std::wstring convert_u32str_to_wstr(const std::u32string &text);
    std::u32string convert_wstr_to_u32str(const std::wstring &text);
    std::filesystem::path get_local_app_data_directory();
}