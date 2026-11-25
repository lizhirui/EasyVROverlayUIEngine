#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

struct laser_point_t
{
    double left = 0.0;
    double top = 0.0;
};

struct laser_sample_t
{
    laser_point_t position;
    bool pinned = false;
};

class laser_pointer_filter
{
    private:
        using time_point = std::chrono::steady_clock::time_point;
        static constexpr double DRAG_RADIUS = 12.0;
        static constexpr double DOUBLE_CLICK_RADIUS = 36.0;
        static constexpr double SECOND_PRESS_DRAG_RADIUS = 20.0;
        static constexpr double PRE_PINCH_RADIUS = 40.0;
        static constexpr double PRE_PINCH_THRESHOLD = 0.15;
        static constexpr double PRE_PINCH_RELEASE_THRESHOLD = 0.10;
        static constexpr double MINIMUM_CUTOFF = 1.25;
        static constexpr double DERIVATIVE_CUTOFF = 1.0;
        static constexpr double SPEED_COEFFICIENT = 0.045;
        static constexpr double MINIMUM_SAMPLE_INTERVAL = 0.001;
        static constexpr double MAXIMUM_WHEEL_INTERVAL = 0.10;
        static constexpr double WHEEL_DEAD_ZONE = 0.18;
        static constexpr double WHEEL_MAXIMUM_RATE = 20.0;
        static constexpr double WHEEL_AXIS_MAXIMUM = 255.0;
        static constexpr auto DOUBLE_CLICK_INTERVAL = std::chrono::milliseconds(500);
        static constexpr auto MAXIMUM_SAMPLE_GAP = std::chrono::milliseconds(250);
        static constexpr auto PRE_PINCH_INTERVAL = std::chrono::milliseconds(350);
        uint64_t target = 0u;
        std::optional<time_point> sampled;
        laser_point_t raw;
        laser_point_t smooth;
        laser_point_t derivative;
        bool button_down = false;
        bool dragging = false;
        bool second_press = false;
        bool pinch_active = false;
        laser_point_t press_raw;
        laser_point_t press_position;
        std::optional<laser_point_t> pinch_position;
        time_point pinch_time;
        std::optional<laser_point_t> click_position;
        time_point click_time;
        uint64_t wheel_target = 0u;
        std::optional<time_point> wheel_time;
        double wheel_remainder = 0.0;

        static double get_alpha(double frequency, double elapsed);
        static double get_distance(laser_point_t first, laser_point_t second);

    public:
        void reset_pointer();
        laser_sample_t update_pointer(uint64_t window, laser_point_t point, bool down, std::optional<double> trigger_value, time_point now);
        int32_t update_wheel(uint64_t window, uint8_t axis, time_point now);
};