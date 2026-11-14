#include "checkbox.h"
#include "common/keyboard_key.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    checkbox::checkbox(const u32string &name) : text_control(name, U"checkbox")
    {
    }

    bool checkbox::is_focusable() const
    {
        return true;
    }

    const u32string &checkbox::get_text() const
    {
        return text;
    }

    void checkbox::set_text(const u32string &next)
    {
        auto change = get_change_guard();
        text = next;
    }

    bool checkbox::get_checked() const
    {
        return checked;
    }

    void checkbox::set_checked(bool next)
    {
        auto change = get_change_guard();
        checked = next;
    }

    void checkbox::process_input(event_data_t &event)
    {
        text_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            return;
        }

        if(event.name == U"click")
        {
            set_checked(!get_checked());
        }
        else if((event.name == U"key_down") && event.data.contains(U"key"))
        {
            auto key = parse_keyboard_key(event.data.get_property<u32string>(U"key"));

            if((key == keyboard_key_t::space) || (key == keyboard_key_t::enter))
            {
                set_checked(!get_checked());
            }
        }
    }

    void checkbox::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        bool hover = get_enabled() && context.is_hovered(*this);

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        double side = min(MARK_SIZE, max(0.0, rectangle.height - (MARK_MARGIN * 2.0)));
        render_rectangle_t mark{rectangle.left + MARK_MARGIN, rectangle.top + ((rectangle.height - side) * 0.5), side, side};
        uint32_t color = get_enabled() ? get_foreground_color() : render_style::get_disabled_color(get_foreground_color());
        context.outline(mark, color);

        if(checked)
        {
            context.draw_line(mark.left + (side * CHECK_START_X_RATIO), mark.top + (side * CHECK_START_Y_RATIO), mark.left + (side * CHECK_MIDDLE_X_RATIO), mark.top + (side * CHECK_MIDDLE_Y_RATIO), color);
            context.draw_line(mark.left + (side * CHECK_MIDDLE_X_RATIO), mark.top + (side * CHECK_MIDDLE_Y_RATIO), mark.left + (side * CHECK_END_X_RATIO), mark.top + (side * CHECK_END_Y_RATIO), color);
        }

        render_rectangle_t caption{(mark.left + side) + TEXT_GAP, rectangle.top, max(0.0, ((rectangle.width - side) - MARK_MARGIN) - (TEXT_GAP * 2.0)), rectangle.height};
        context.draw_text(text, get_font(), caption, color);

        if(context.is_focused(*this))
        {
            context.outline(rectangle, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
        }
    }

    void checkbox::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void checkbox::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        text_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void checkbox::process_property_change(event_data_t &event)
    {
        text_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"text")
        {
            on_text_changed.call(*this, event);
        }

        if(key == U"checked")
        {
            on_checked_changed.call(*this, event);
        }
    }
}