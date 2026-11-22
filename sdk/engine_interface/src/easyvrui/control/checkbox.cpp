#include "checkbox.h"
#include "common/keyboard_key.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    checkbox::checkbox(const u32string &name) : text_control(name, U"checkbox")
    {
        set_background_color(0u);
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
        auto retained_owner = get_retained_owner();

        if(text == next)
        {
            return;
        }

        auto previous = text;
        text = next;
        notify_property_changed(U"text", previous, text, &on_text_changed);
    }

    bool checkbox::get_checked() const
    {
        return checked;
    }

    void checkbox::set_checked(bool next)
    {
        auto retained_owner = get_retained_owner();

        if(checked == next)
        {
            return;
        }

        auto previous = checked;
        checked = next;
        notify_property_changed(U"checked", previous, checked, &on_checked_changed);
    }

    void checkbox::process_input(control_input_event_args_t &event)
    {
        text_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            return;
        }

        if(event.type == control_input_type_t::click)
        {
            set_checked(!get_checked());
        }
        else if((event.type == control_input_type_t::key_down) && !event.key.empty())
        {
            auto key = parse_keyboard_key(event.key);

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
}