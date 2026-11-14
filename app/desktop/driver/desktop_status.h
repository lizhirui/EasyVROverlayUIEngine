#pragma once

#include <string>

class desktop_status
{
    public:
        enum class network_state_t
        {
            online,
            offline,
            unknown
        };

        static std::u32string get_clock_text();
        static network_state_t get_network_state();
};