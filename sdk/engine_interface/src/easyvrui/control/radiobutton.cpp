#include "radiobutton.h"
#include "container_control.h"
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

    radiobutton::radiobutton(const u32string &name) : text_control(name, U"radiobutton")
    {
        set_background_color(0u);
    }

    bool radiobutton::is_focusable() const
    {
        return true;
    }

    const u32string &radiobutton::get_text() const
    {
        return text;
    }

    void radiobutton::set_text(const u32string &next)
    {
        auto retained_owner = get_retained_owner();
        auto previous = text;
        text = next;
        notify_property_changed(U"text", previous, text, &on_text_changed);
    }

    bool radiobutton::get_checked() const
    {
        return checked;
    }

    void radiobutton::set_checked(bool next)
    {
        auto retained_owner = get_retained_owner();
        auto previous = checked;

        if(next)
        {
            if(auto owner_container = dynamic_cast<container_control *>(get_parent()))
            {
                auto control_list = owner_container->get_control_list().get_item_list();

                for(auto child : control_list)
                {
                    auto peer = dynamic_cast<radiobutton *>(child);

                    if(((peer != nullptr) && (peer != this)) && peer->get_checked())
                    {
                        peer->set_checked(false);
                    }
                }
            }
        }

        checked = next;
        notify_property_changed(U"checked", previous, checked, &on_checked_changed);
    }

    void radiobutton::process_input(control_input_event_args_t &event)
    {
        text_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            return;
        }

        if(event.type == control_input_type_t::click)
        {
            set_checked(true);
        }
        else if((event.type == control_input_type_t::key_down) && !event.key.empty())
        {
            auto key = parse_keyboard_key(event.key);

            if((key == keyboard_key_t::space) || (key == keyboard_key_t::enter))
            {
                set_checked(true);
            }
        }
    }

    void radiobutton::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        bool hover = get_enabled() && context.is_hovered(*this);

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        double diameter = min(MARK_SIZE, max(0.0, rectangle.height - (MARK_MARGIN * 2.0)));
        double center_x = (rectangle.left + MARK_MARGIN) + (diameter * 0.5);
        double center_y = rectangle.top + (rectangle.height * 0.5);
        uint32_t color = get_enabled() ? get_foreground_color() : render_style::get_disabled_color(get_foreground_color());
        context.outline_ellipse(center_x, center_y, diameter * 0.5, diameter * 0.5, color);

        if(checked)
        {
            context.fill_circle(center_x, center_y, diameter * INNER_RADIUS_RATIO, color);
        }

        render_rectangle_t caption{((rectangle.left + MARK_MARGIN) + diameter) + TEXT_GAP, rectangle.top, max(0.0, ((rectangle.width - diameter) - MARK_MARGIN) - (TEXT_GAP * 2.0)), rectangle.height};
        context.draw_text(text, get_font(), caption, color);

        if(context.is_focused(*this))
        {
            context.outline(rectangle, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
        }
    }
}