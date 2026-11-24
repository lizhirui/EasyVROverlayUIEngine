#pragma once

#include "engine_interface_api.h"
#include "error.h"
#include <compare>
#include <cstdint>
#include <optional>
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
        bool underline = false;
        bool strikethrough = false;

        bool operator==(const font_t &other) const = default;
    };

    struct rich_text_font_t
    {
        std::optional<std::u32string> family;
        std::optional<uint64_t> size;
        std::optional<bool> bold;
        std::optional<bool> italic;
        std::optional<bool> underline;
        std::optional<bool> strikethrough;

        auto operator<=>(const rich_text_font_t &other) const = default;
    };

    struct rich_text_t
    {
        std::u32string text;
        std::optional<uint32_t> foreground_color;
        std::optional<uint32_t> background_color;
        rich_text_font_t font;

        auto operator<=>(const rich_text_t &other) const = default;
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