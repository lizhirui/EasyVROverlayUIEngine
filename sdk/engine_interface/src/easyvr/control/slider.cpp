#include "slider.h"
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

namespace easyvr
{
    using namespace std;

    slider::slider(const u32string &name) : control(name, U"slider")
    {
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
        auto change = get_change_guard();
        minimum = next;
        value = clamp(value, minimum, maximum);
    }

    int64_t slider::get_maximum() const
    {
        return maximum;
    }

    void slider::set_maximum(int64_t next)
    {
        REQUIRE(next > minimum, error_key_t::property_type_mismatch, "maximum");
        auto change = get_change_guard();
        maximum = next;
        value = clamp(value, minimum, maximum);
    }

    int64_t slider::get_value() const
    {
        return value;
    }

    void slider::set_value(int64_t next)
    {
        auto change = get_change_guard();
        value = clamp(next, minimum, maximum);
    }

    const u32string &slider::get_orientation() const
    {
        return orientation;
    }

    void slider::set_orientation(const u32string &next)
    {
        REQUIRE((next == U"horizontal") || (next == U"vertical"), error_key_t::property_type_mismatch, "orientation");
        auto change = get_change_guard();
        orientation = next;
    }

    void slider::update_from_pointer(event_data_t &event)
    {
        if(!event.data.contains(U"x") || !event.data.contains(U"y"))
        {
            return;
        }

        bool vertical = orientation == U"vertical";
        double extent = vertical ? static_cast<double>(get_rect().height) : static_cast<double>(get_rect().width);

        if(extent <= (THUMB_RADIUS * 2.0))
        {
            return;
        }

        double point = event.data.get_property<double>(vertical ? U"y" : U"x");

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

    void slider::process_input(event_data_t &event)
    {
        control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            if(dragging)
            {
                dragging = false;
                event_data_t ended{*this, {}, U"drag_end"};
                on_drag_end.call(*this, ended);
            }

            return;
        }

        if(event.name == U"pointer_down")
        {
            dragging = true;
            event_data_t started{*this, {}, U"drag_start"};
            on_drag_start.call(*this, started);
            update_from_pointer(event);
        }
        else if((event.name == U"pointer_move") && dragging)
        {
            update_from_pointer(event);
        }
        else if((event.name == U"pointer_up") && dragging)
        {
            dragging = false;
            event_data_t ended{*this, {}, U"drag_end"};
            on_drag_end.call(*this, ended);
        }
        else if((event.name == U"click") && !dragging)
        {
            update_from_pointer(event);
        }
        else if((event.name == U"key_down") && event.data.contains(U"key"))
        {
            auto key = parse_keyboard_key(event.data.get_property<u32string>(U"key"));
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
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        bool vertical = orientation == U"vertical";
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

    void slider::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        control::get_property_container(result);
    }

    void slider::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            int64_t next_minimum = property_map.contains(U"minimum") ? property_map.get_property<int64_t>(U"minimum") : minimum;
            int64_t next_maximum = property_map.contains(U"maximum") ? property_map.get_property<int64_t>(U"maximum") : maximum;

            if(property_map.contains(U"minimum") || property_map.contains(U"maximum"))
            {
                REQUIRE(next_minimum < next_maximum, error_key_t::property_type_mismatch, "minimum/maximum");

                if(next_minimum >= maximum)
                {
                    set_maximum(next_maximum);
                    set_minimum(next_minimum);
                }
                else
                {
                    set_minimum(next_minimum);
                    set_maximum(next_maximum);
                }
            }
        });

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void slider::process_property_change(event_data_t &event)
    {
        control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"minimum")
        {
            on_minimum_changed.call(*this, event);
        }

        if(key == U"maximum")
        {
            on_maximum_changed.call(*this, event);
        }

        if(key == U"value")
        {
            on_value_changed.call(*this, event);
        }

        if(key == U"orientation")
        {
            on_orientation_changed.call(*this, event);
        }
    }
}