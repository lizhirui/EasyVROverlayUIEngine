#include "label.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    label::label(const u32string &name) : text_control(name, U"label")
    {
        set_background_color(0u);
    }

    const u32string &label::get_text() const
    {
        return text;
    }

    void label::set_text(const u32string &value)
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

    void label::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
        uint32_t foreground = get_foreground_color();

        if(!get_enabled())
        {
            foreground = render_style::get_disabled_color(foreground);
        }

        context.draw_text(get_text(), get_font(), inside, foreground);
    }
}