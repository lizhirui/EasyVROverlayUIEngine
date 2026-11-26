#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct display_monitor_t
{
    uint64_t screen_id = 0u;
    std::u32string monitor_key;
    std::u32string display_name;
    int64_t left = 0;
    int64_t top = 0;
    uint64_t width = 0u;
    uint64_t height = 0u;
    bool primary = false;
};

class display_monitor
{
    public:
        static std::vector<display_monitor_t> get_monitor_list();
};