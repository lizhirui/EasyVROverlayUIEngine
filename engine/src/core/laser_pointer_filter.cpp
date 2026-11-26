#include "laser_pointer_filter.h"
#include "common/value.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace std;

double laser_pointer_filter::get_alpha(double frequency, double elapsed)
{
    double period = 1.0 / ((2.0 * numbers::pi_v<double>)*frequency);
    return elapsed / (elapsed + period);
}

double laser_pointer_filter::get_distance(laser_point_t first, laser_point_t second)
{
    return hypot(first.left - second.left, first.top - second.top);
}

void laser_pointer_filter::reset_pointer()
{
    target = 0u;
    sampled.reset();
    button_down = false;
    dragging = false;
    second_press = false;
    pinch_active = false;
    pinch_position.reset();
    click_position.reset();
    wheel_target = 0u;
    wheel_time.reset();
    wheel_remainder = 0.0;
}

laser_sample_t laser_pointer_filter::update_pointer(uint64_t window, laser_point_t point, bool down, optional<double> trigger_value, time_point now)
{
    if(window != target)
    {
        reset_pointer();
        target = window;
    }

    laser_point_t previous = sampled ? smooth : point;

    if(!sampled || ((now - (*sampled)) > MAXIMUM_SAMPLE_GAP))
    {
        smooth = point;
        derivative = {};
    }
    else
    {
        double elapsed = max(chrono::duration<double>(now - (*sampled)).count(), MINIMUM_SAMPLE_INTERVAL);
        double derivative_alpha = get_alpha(DERIVATIVE_CUTOFF, elapsed);
        derivative.left = lerp(derivative.left, (point.left - raw.left) / elapsed, derivative_alpha);
        derivative.top = lerp(derivative.top, (point.top - raw.top) / elapsed, derivative_alpha);
        double cutoff = MINIMUM_CUTOFF + (SPEED_COEFFICIENT * hypot(derivative.left, derivative.top));
        double alpha = get_alpha(cutoff, elapsed);
        smooth.left = lerp(smooth.left, point.left, alpha);
        smooth.top = lerp(smooth.top, point.top, alpha);
    }

    raw = point;
    sampled = now;

    if(!trigger_value || ((*trigger_value) <= PRE_PINCH_RELEASE_THRESHOLD))
    {
        pinch_active = false;
        pinch_position.reset();
    }
    else if(!pinch_active && ((*trigger_value) >= PRE_PINCH_THRESHOLD))
    {
        pinch_active = true;
        pinch_position = previous;
        pinch_time = now;
    }

    if(down && !button_down)
    {
        button_down = true;
        dragging = false;
        press_raw = point;
        press_position = smooth;
        bool recent_pinch = (pinch_position && ((now - pinch_time) <= PRE_PINCH_INTERVAL)) && (get_distance(point, *pinch_position) <= PRE_PINCH_RADIUS);

        if(recent_pinch)
        {
            press_position = *pinch_position;
        }

        second_press = ((click_position && ((now - click_time) <= DOUBLE_CLICK_INTERVAL)) && (get_distance(point, *click_position) <= PRE_PINCH_RADIUS)) && ((get_distance(smooth, *click_position) <= DOUBLE_CLICK_RADIUS) || (recent_pinch && (get_distance(*pinch_position, *click_position) <= DOUBLE_CLICK_RADIUS)));

        if(second_press)
        {
            press_position = *click_position;
        }

        click_position.reset();
    }
    else if(down && (get_distance(point, press_raw) > (second_press ? SECOND_PRESS_DRAG_RADIUS : DRAG_RADIUS)))
    {
        dragging = true;
    }

    if(!button_down)
    {
        return {smooth, false};
    }

    if(!down)
    {
        button_down = false;

        if(!dragging)
        {
            click_position = press_position;
            click_time = now;
        }
    }

    return dragging ? laser_sample_t{smooth, false} : laser_sample_t{press_position, true};
}

int32_t laser_pointer_filter::update_wheel(uint64_t window, uint8_t axis, time_point now)
{
    double center = static_cast<double>(controller_input_t::JOYSTICK_NEUTRAL);
    double delta = static_cast<double>(axis) - center;
    double normalized = delta / ((delta > 0.0) ? (WHEEL_AXIS_MAXIMUM - center) : center);
    double magnitude = abs(normalized);

    if((window == 0u) || (magnitude <= WHEEL_DEAD_ZONE))
    {
        wheel_target = 0u;
        wheel_time.reset();
        wheel_remainder = 0.0;
        return 0;
    }

    double speed = -copysign(((magnitude - WHEEL_DEAD_ZONE) / (1.0 - WHEEL_DEAD_ZONE)) * WHEEL_MAXIMUM_RATE, normalized);

    if((!wheel_time || (wheel_target != window)) || ((wheel_remainder * speed) < 0.0))
    {
        wheel_target = window;
        wheel_time = now;
        wheel_remainder = 0.0;
        return 0;
    }

    double elapsed = clamp(chrono::duration<double>(now - (*wheel_time)).count(), 0.0, MAXIMUM_WHEEL_INTERVAL);
    wheel_time = now;
    wheel_remainder += speed * elapsed;
    int32_t step = static_cast<int32_t>(wheel_remainder);
    wheel_remainder -= static_cast<double>(step);
    return step;
}