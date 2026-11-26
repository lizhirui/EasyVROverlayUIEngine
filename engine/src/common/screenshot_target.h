#pragma once

#include <cstdint>

enum class screenshot_target_t : uint32_t
{
    none,
    global,
    window
};