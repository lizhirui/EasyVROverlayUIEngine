#pragma once

#include <cstdint>

enum class overlay_sort_order_t : uint32_t
{
    window = 0u,
    laser = 1000u,
    screenshot_toast = 1001u
};