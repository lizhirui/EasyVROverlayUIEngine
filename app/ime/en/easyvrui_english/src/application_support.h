#pragma once

#include <easyvrui/common/error.h>
#include <source_location>
#include <string>
#include <vector>

#define ENGLISH_IME_REQUIRE(condition, key, ...)                                                                                       \
    do                                                                                                                                 \
    {                                                                                                                                  \
        if(!(condition))                                                                                                               \
        {                                                                                                                              \
            throw ::easyvrui::engine_error((key), std::vector<std::string>{__VA_ARGS__}, std::source_location::current(), #condition); \
        }                                                                                                                              \
    } while(false)