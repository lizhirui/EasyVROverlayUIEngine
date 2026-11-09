#pragma once

#include "easyvr/control/window.h"
#include <cstdint>
#include <string>

class desktop_window : public easyvr::window
{
    private:
        static constexpr uint64_t WINDOW_WIDTH = 720u;
        static constexpr uint64_t WINDOW_HEIGHT = 480u;
        static constexpr double WINDOW_PHYSICAL_WIDTH = 0.8;
        static constexpr double WINDOW_DISTANCE = 1.2;

        void desktop_window_shown(easyvr::control_base &source, easyvr::event_data_t &event);

    public:
        explicit desktop_window(const std::u32string &name);
};