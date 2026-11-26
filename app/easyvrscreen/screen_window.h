#pragma once

#include "screen_window_ui.h"
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

class screen_window : public screen_window_ui
{
    private:
        bool curvature_adjusting = false;
        bool applying_layout_curvature = false;
        static constexpr std::chrono::seconds CAPTURE_RETRY_DELAY{2};
        uint64_t display_width = 0u;
        uint64_t display_height = 0u;
        std::optional<std::chrono::steady_clock::time_point> report_capture_after;

        void resize_screen();

    public:
        std::function<void(screen_window &)> select_target;
        std::function<void(screen_window &)> save_transform;
        std::function<void(screen_window &)> refresh_rate;

        explicit screen_window(const std::u32string &name);
        void set_layout_curvature(double value);
        easyvrui::screen &get_screen_control() const;
        uint64_t get_display_width() const;
        uint64_t get_display_height() const;
        bool check_capture_failure(std::chrono::steady_clock::time_point now);
        void bind_display(uint64_t id, uint64_t width, uint64_t height, uint64_t logical_width, uint64_t logical_height);
};