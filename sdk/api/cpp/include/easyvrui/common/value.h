#pragma once

#include "engine_interface_api.h"
#include "error.h"
#include <cstdint>
#include <string>
#include <vector>

namespace easyvrui
{
    using std::string;
    using std::u32string;

    enum class orientation_t
    {
        horizontal,
        vertical
    };

    enum class horizontal_alignment_t
    {
        left,
        center,
        right
    };

    enum class vertical_alignment_t
    {
        top,
        center,
        bottom
    };

    struct font_t
    {
        static constexpr uint64_t DEFAULT_SIZE = uint64_t{18u};
        u32string family = U"Segoe UI";
        uint64_t size = DEFAULT_SIZE;
        bool bold = false;
        bool italic = false;

        bool operator==(const font_t &other) const = default;
    };

    struct rectangle_t
    {
        uint64_t left = 0u;
        uint64_t top = 60u;
        uint64_t width = 160u;
        uint64_t height = 40u;

        bool operator==(const rectangle_t &other) const = default;
    };
}