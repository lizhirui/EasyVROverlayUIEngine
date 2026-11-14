#include "button.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
{
    button::button(const u32string &name) : button(name, U"button")
    {
    }

    button::button(const u32string &name, const u32string &type) : text_control(name, type)
    {
    }

    bool button::is_focusable() const
    {
        return true;
    }

    const u32string &button::get_text() const
    {
        return text;
    }

    void button::set_text(const u32string &value)
    {
        auto change = get_change_guard();
        text = value;
    }

    void button::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());
        bool hover = get_enabled() && context.is_hovered(*this);

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        uint32_t foreground = get_foreground_color();

        if(!get_enabled())
        {
            foreground = render_style::get_disabled_color(foreground);
        }

        auto inside = context.get_inset_rectangle(*this, render_style::BUTTON_HORIZONTAL_PADDING, render_style::BUTTON_HORIZONTAL_PADDING);
        context.draw_text(get_text(), get_font(), inside, foreground, true);
        bool focus = context.is_focused(*this);
        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }

    void button::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void button::set_property_container(const property_container &property_map, property_error_list_t *error_list)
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

    void button::process_property_change(event_data_t &event)
    {
        text_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"text")
        {
            on_text_changed.call(*this, event);
        }
    }
}