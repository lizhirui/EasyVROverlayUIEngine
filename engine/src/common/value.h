#pragma once

#include "error.h"
#include <json.hpp>
#include <cstdint>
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

struct font_t
{
    static constexpr uint64_t DEFAULT_SIZE = uint64_t{18u};
    u32string family = U"Segoe UI";
    uint64_t size = DEFAULT_SIZE;
    bool bold = false;
    bool italic = false;

    bool operator==(const font_t &other) const = default;
};

using json = nlohmann::json;
controller_button_state_t get_controller_button_state(const json &value);
double read_number(const json &value, string_view field);
uint64_t read_unsigned(const json &value, string_view field);