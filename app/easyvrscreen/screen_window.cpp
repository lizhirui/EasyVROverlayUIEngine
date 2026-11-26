#include "screen_window.h"
#include <utility>

using namespace easyvrui;
using namespace std;

screen_window::screen_window(const u32string &name) : screen_window_ui(name)
{
    auto select = [this](control_base &, const event_args_t &)
    {
        if(select_target)
        {
            select_target(*this);
        }
    };

    auto save = [this](control_base &, const interaction_end_event_args_t &event)
    {
        if(!event.cancelled && save_transform)
        {
            save_transform(*this);
        }
    };

    auto update_rate = [this](control_base &, const event_args_t &)
    {
        if(refresh_rate)
        {
            refresh_rate(*this);
        }
    };

    on_activated.add(select);
    on_pointer_enter.add(select);
    on_pointer_move.add(select);
    get_screen_control().on_pointer_enter.add(select);
    get_screen_control().on_pointer_move.add(select);
    on_move_end.add(save);
    on_resize_end.add(save);
    on_scale_end.add(save);

    on_curvature_adjust_start.add([this](control_base &, const event_args_t &)
    {
        curvature_adjusting = true;
    });

    on_curvature_adjust_end.add([this, save](control_base &source, const interaction_end_event_args_t &event)
    {
        curvature_adjusting = false;
        save(source, event);
    });

    on_curvature_changed.add([this](control_base &, const event_args_t &)
    {
        if((!applying_layout_curvature && !curvature_adjusting) && ((get_curvature() == 0.0) && save_transform))
        {
            save_transform(*this);
        }
    });

    get_screen_control().on_capture_frame_rate_changed.add(update_rate);
    get_screen_control().on_render_frame_rate_changed.add(update_rate);

    get_screen_control().on_screen_unavailable.add([this](control_base &, const event_args_t &)
    {
        report_capture_after = chrono::steady_clock::now() + CAPTURE_RETRY_DELAY;
    });

    get_screen_control().on_screen_restored.add([this](control_base &, const event_args_t &)
    {
        report_capture_after.reset();
    });

    on_size_changed.add([this](control_base &, const event_args_t &)
    {
        resize_screen();
    });
}

void screen_window::set_layout_curvature(double value)
{
    bool previous = exchange(applying_layout_curvature, true);

    try
    {
        set_curvature(value);
    }
    catch(...)
    {
        applying_layout_curvature = previous;
        throw;
    }

    applying_layout_curvature = previous;
}

easyvrui::screen &screen_window::get_screen_control() const
{
    return *screen_display;
}

uint64_t screen_window::get_display_width() const
{
    return display_width;
}

uint64_t screen_window::get_display_height() const
{
    return display_height;
}

void screen_window::resize_screen()
{
    get_screen_control().set_rect({0u, 0u, get_rect().width, get_rect().height});
}

bool screen_window::check_capture_failure(chrono::steady_clock::time_point now)
{
    if(!report_capture_after || (now < *report_capture_after))
    {
        return false;
    }

    report_capture_after.reset();
    return !get_screen_control().get_screen_available();
}

void screen_window::bind_display(uint64_t id, uint64_t width, uint64_t height, uint64_t logical_width, uint64_t logical_height)
{
    get_screen_control().set_screen_id(id);

    if((display_width == width) && (display_height == height))
    {
        return;
    }

    display_width = width;
    display_height = height;
    set_size(logical_width, logical_height);
    resize_screen();
}