#pragma once

#include "engine_interface_api.h"
#include "common/error.h"
#include <cstdint>
#include <string>

namespace easyvr
{
    using std::u32string;

    enum class reference_object_type_t
    {
        world,
        body,
        head,
        left,
        right,
        window,
        input_ui
    };

    ENGINE_INTERFACE_API u32string get_reference_object_type_name(reference_object_type_t value);
    ENGINE_INTERFACE_API reference_object_type_t parse_reference_object_type(const u32string &value);

    struct reference_object_t
    {
        reference_object_type_t type = reference_object_type_t::world;
        uint64_t window = 0u;

        ENGINE_INTERFACE_API bool is_window() const;
        ENGINE_INTERFACE_API bool operator==(const reference_object_t &other) const;
    };
}