#pragma once

#include "easyvrui/common/error.h"

namespace easyvrui
{
    [[noreturn]] void fail(error_key_t key, const source_location &location = source_location::current(), string_view condition = {});
    void require_condition(bool condition, string_view expression, error_key_t key = error_key_t::unknown, const source_location &location = source_location::current());
    [[noreturn]] void fail(error_key_t key, string argument, const source_location &location = source_location::current(), string_view condition = {});
    void require_condition(bool condition, string_view expression, error_key_t key, string argument, const source_location &location = source_location::current());
    [[noreturn]] void fail(error_key_t key, vector<string> argument_list, const source_location &location = source_location::current(), string_view condition = {});
    void require_condition(bool condition, string_view expression, error_key_t key, vector<string> argument_list, const source_location &location = source_location::current());

#define REQUIRE(condition, ...) require_condition((condition), #condition __VA_OPT__(, ) __VA_ARGS__)

}

#define REQUIRE(condition, ...) require_condition((condition), #condition __VA_OPT__(, ) __VA_ARGS__)