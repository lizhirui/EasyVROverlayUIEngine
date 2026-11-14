#include "radiobutton.h"
#include "container_control.h"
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

    radiobutton::radiobutton(const u32string &name) : text_control(name, U"radiobutton")
    {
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
        auto change = get_change_guard();
        text = next;
    }

    bool radiobutton::get_checked() const
    {
        return checked;
    }

    void radiobutton::set_checked(bool next)
    {
        auto change = get_change_guard();

        if(next)
        {
            if(auto owner_container = dynamic_cast<container_control *>(get_parent()))
            {
                for(auto child : owner_container->get_child_list())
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
    }

    void radiobutton::process_input(event_data_t &event)
    {
        text_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            return;
        }

        if(event.name == U"click")
        {
            set_checked(true);
        }
        else if((event.name == U"key_down") && event.data.contains(U"key"))
        {
            auto key = parse_keyboard_key(event.data.get_property<u32string>(U"key"));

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

    void radiobutton::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void radiobutton::set_property_container(const property_container &property_map, property_error_list_t *error_list)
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

    void radiobutton::process_property_change(event_data_t &event)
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