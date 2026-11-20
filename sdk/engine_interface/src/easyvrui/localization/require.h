#pragma once

#include "easyvrui/localization/error.h"

namespace easyvrui
{
    void require_transport_condition(bool condition, string_view expression, language_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current());
}

#define REQUIRE_TRANSPORT(condition, ...) require_transport_condition((condition), #condition __VA_OPT__(, ) __VA_ARGS__)