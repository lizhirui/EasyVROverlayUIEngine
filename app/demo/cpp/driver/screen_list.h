#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct screen_option_t
{
    uint64_t id = 0u;
    std::u32string name;
    uint64_t width = 0u;
    uint64_t height = 0u;
};

std::vector<screen_option_t> get_available_screen_option_list();