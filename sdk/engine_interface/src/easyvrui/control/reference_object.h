#pragma once

#include "engine_interface_api.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    enum class reference_object_t
    {
        world,
        body,
        head,
        left,
        right
    };

    ENGINE_INTERFACE_API u32string get_reference_object_name(reference_object_t value);
    ENGINE_INTERFACE_API reference_object_t parse_reference_object(const u32string &value);
}