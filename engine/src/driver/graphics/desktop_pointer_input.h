#pragma once

#include "screen_capture.h"
#include <cstdint>
#include <string_view>

struct virtual_desktop_t
{
    int32_t left = 0;
    int32_t top = 0;
    int32_t width = 0;
    int32_t height = 0;
};

struct desktop_pointer_position_t
{
    int32_t x = 0;
    int32_t y = 0;
    uint32_t absolute_x = 0u;
    uint32_t absolute_y = 0u;
};

class desktop_pointer_input
{
    public:
        desktop_pointer_input() = default;
        static desktop_pointer_position_t map_position(const screen_info_t &screen, const virtual_desktop_t &desktop, double horizontal, double vertical);
        bool release_pointer() const;
        bool send_pointer(const screen_info_t &screen, double horizontal, double vertical, std::string_view action, int64_t steps, bool horizontal_scroll) const;
};