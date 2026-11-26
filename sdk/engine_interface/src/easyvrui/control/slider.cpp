#include "slider.h"
#include "scrollpanel.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include "common/keyboard_key.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    slider::slider(const u32string &name) : control(name, U"slider")
    {
        set_background_color(0u);
    }

    bool slider::is_focusable() const
    {
        return true;
    }

    int64_t slider::get_minimum() const
    {
        return minimum;
    }

    void slider::set_minimum(int64_t next)
    {
        REQUIRE(next < maximum, error_key_t::property_type_mismatch, "minimum");
        auto retained_owner = get_retained_owner();
        auto previous_bound = minimum;
        auto previous_value = value;
        minimum = next;
        value = clamp(value, minimum, maximum);
        auto committed_value = value;
        notify_property_changed(U"minimum", previous_bound, next, &on_minimum_changed);
        notify_property_changed(U"value", previous_value, committed_value, &on_value_changed);
    }

    int64_t slider::get_maximum() const
    {
        return maximum;
    }

    void slider::set_maximum(int64_t next)
    {
        REQUIRE(next > minimum, error_key_t::property_type_mismatch, "maximum");
        auto retained_owner = get_retained_owner();
        auto previous_bound = maximum;
        auto previous_value = value;
        maximum = next;
        value = clamp(value, minimum, maximum);
        auto committed_value = value;
        notify_property_changed(U"maximum", previous_bound, next, &on_maximum_changed);
        notify_property_changed(U"value", previous_value, committed_value, &on_value_changed);
    }

    int64_t slider::get_value() const
    {
        return value;
    }

    void slider::set_value(int64_t next)
    {
        auto retained_owner = get_retained_owner();
        auto previous = value;
        value = clamp(next, minimum, maximum);
        notify_property_changed(U"value", previous, value, &on_value_changed);
    }

    orientation_t slider::get_orientation() const
    {
        return orientation;
    }

    void slider::set_orientation(orientation_t next)
    {
        REQUIRE((next == orientation_t::horizontal) || (next == orientation_t::vertical), error_key_t::property_type_mismatch, "orientation");
        auto retained_owner = get_retained_owner();
        auto previous = orientation;
        orientation = next;
        notify_property_changed(U"orientation", static_cast<int32_t>(previous), static_cast<int32_t>(orientation), &on_orientation_changed);
    }

    void slider::update_from_pointer(control_input_event_args_t &event)
    {
        if(!event.has_local_position || !event.has_local_position)
        {
            return;
        }

        bool vertical = orientation == orientation_t::vertical;
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double extent = vertical ? rectangle.height : rectangle.width;

        if(extent <= (THUMB_RADIUS * 2.0))
        {
            return;
        }

        double point = vertical ? event.y : event.x;

        if(!isfinite(point))
        {
            return;
        }

        double fraction = clamp((point - THUMB_RADIUS) / (extent - (THUMB_RADIUS * 2.0)), 0.0, 1.0);
        fraction = vertical ? (1.0 - fraction) : fraction;

        if(fraction <= 0.0)
        {
            set_value(minimum);
            return;
        }

        if(fraction >= 1.0)
        {
            set_value(maximum);
            return;
        }

        uint64_t span = static_cast<uint64_t>(maximum) - static_cast<uint64_t>(minimum);
        double rounded = round(fraction * static_cast<double>(span));

        if(rounded >= static_cast<double>(span))
        {
            set_value(maximum);
            return;
        }

        uint64_t offset = min(span, static_cast<uint64_t>(rounded));
        set_value(bit_cast<int64_t>(static_cast<uint64_t>(minimum) + offset));
    }

    void slider::process_input(control_input_event_args_t &event)
    {
        control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            if(dragging)
            {
                dragging = false;
                interaction_end_event_args_t ended{{}, event.cancelled};
                on_drag_end.call(*this, ended);
            }

            return;
        }

        if((event.type == control_input_type_t::pointer_down) && !dragging)
        {
            dragging = true;
            drag_hand = event.hand;
            event_args_t started;
            on_drag_start.call(*this, started);

            if(dragging)
            {
                update_from_pointer(event);
            }
        }
        else if((event.type == control_input_type_t::pointer_move) && (dragging && (event.hand == drag_hand)))
        {
            update_from_pointer(event);
        }
        else if((event.type == control_input_type_t::pointer_up) && (dragging && (event.hand == drag_hand)))
        {
            dragging = false;
            interaction_end_event_args_t ended{{}, event.cancelled};
            on_drag_end.call(*this, ended);
        }
        else if((event.type == control_input_type_t::click) && !dragging)
        {
            update_from_pointer(event);
        }
        else if((event.type == control_input_type_t::key_down) && !event.key.empty())
        {
            auto key = parse_keyboard_key(event.key);
            bool decrease = (key == keyboard_key_t::left) || (key == keyboard_key_t::down);
            bool increase = (key == keyboard_key_t::right) || (key == keyboard_key_t::up);

            if(decrease || increase)
            {
                if(increase && (value < maximum))
                {
                    set_value(value + int64_t{1});
                }
                else if(decrease && (value > minimum))
                {
                    set_value(value - int64_t{1});
                }
            }
        }
    }

    void slider::render(render_context &context) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        context.fill(rectangle, get_background_color());
        bool vertical = orientation == orientation_t::vertical;
        double extent = vertical ? rectangle.height : rectangle.width;
        double travel = max(0.0, extent - (THUMB_RADIUS * 2.0));
        uint64_t span = static_cast<uint64_t>(maximum) - static_cast<uint64_t>(minimum);
        uint64_t offset = static_cast<uint64_t>(value) - static_cast<uint64_t>(minimum);
        double fraction = static_cast<double>(offset) / static_cast<double>(span);
        double position = THUMB_RADIUS + (travel * (vertical ? (1.0 - fraction) : fraction));
        double center_x = vertical ? (rectangle.left + (rectangle.width * 0.5)) : (rectangle.left + position);
        double center_y = vertical ? (rectangle.top + position) : (rectangle.top + (rectangle.height * 0.5));
        render_rectangle_t track = vertical ? render_rectangle_t{rectangle.left + ((rectangle.width - TRACK_THICKNESS) * 0.5), rectangle.top + THUMB_RADIUS, TRACK_THICKNESS, travel} : render_rectangle_t{rectangle.left + THUMB_RADIUS, rectangle.top + ((rectangle.height - TRACK_THICKNESS) * 0.5), travel, TRACK_THICKNESS};
        context.fill(track, render_style::NORMAL_OUTLINE_COLOR);
        uint32_t color = get_enabled() ? render_style::FOCUSED_OUTLINE_COLOR : render_style::get_disabled_color(render_style::FOCUSED_OUTLINE_COLOR);
        context.fill_circle(center_x, center_y, THUMB_RADIUS, color);

        if(context.is_focused(*this))
        {
            context.outline(rectangle, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
        }
    }
}