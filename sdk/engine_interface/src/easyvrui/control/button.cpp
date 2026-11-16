#include "button.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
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
        auto retained_owner = get_retained_owner();

        if(text == value)
        {
            return;
        }

        property_value previous = text;
        text = value;
        notify_property_changed(U"text", previous, text, &on_text_changed);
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
}