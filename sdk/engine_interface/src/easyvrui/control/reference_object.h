#pragma once

#include "engine_interface_api.h"
#include <string>

namespace easyvrui
{
    using std::u32string;

    enum class reference_object_type_t
    {
        world,
        body,
        head,
        left,
        right
    };

    ENGINE_INTERFACE_API u32string get_reference_object_type_name(reference_object_type_t value);
    ENGINE_INTERFACE_API reference_object_type_t parse_reference_object_type(const u32string &value);

    struct reference_object_t
    {
        reference_object_type_t type = reference_object_type_t::world;

        bool operator==(const reference_object_t &other) const = default;
    };
}