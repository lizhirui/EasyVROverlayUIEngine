#pragma once

#include "error.h"
#include <json.hpp>
#include <cstdint>
#include <compare>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using std::string;
using std::u32string;

struct controller_input_t
{
    static constexpr uint8_t JOYSTICK_NEUTRAL = 128u;
    bool trigger = false;
    bool grip = false;
    uint8_t joystick_x = JOYSTICK_NEUTRAL;
    uint8_t joystick_y = JOYSTICK_NEUTRAL;
    bool joystick_pressed = false;
    bool primary = false;
    bool secondary = false;
    std::optional<double> trigger_value{};

    bool operator==(const controller_input_t &other) const = default;
};

struct controller_button_state_t
{
    bool trigger = false;
    bool grip = false;
    bool joystick_pressed = false;
    bool primary = false;
    bool secondary = false;

    bool operator==(const controller_button_state_t &other) const = default;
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

using json = nlohmann::json;
controller_button_state_t get_controller_button_state(const json &value);
double read_number(const json &value, string_view field);
uint64_t read_unsigned(const json &value, string_view field);