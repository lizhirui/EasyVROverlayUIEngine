#pragma once

#include "engine_interface_api.h"
#include <array>
#include <cstdint>
#include <string>

namespace easyvrui
{
    struct ENGINE_INTERFACE_API color_t
    {
        uint32_t value = 0u;

        color_t() = default;
        explicit color_t(uint32_t value);
        std::array<uint8_t, 4u> get_rgba() const;
        std::string get_hex() const;
        color_t create_with_alpha(uint8_t alpha) const;
        bool operator==(const color_t &other) const = default;
    };
}