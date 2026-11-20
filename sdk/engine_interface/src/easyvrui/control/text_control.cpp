#include "text_control.h"
#include "easyvrui/common/require.h"
#include "common/value.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    text_control::text_control(const u32string &name, const u32string &type) : control(name, type)
    {
    }

    uint32_t text_control::get_foreground_color() const
    {
        return foreground_color;
    }

    void text_control::set_foreground_color(uint32_t value)
    {
        auto retained = get_retained_owner();

        if(foreground_color == value)
        {
            return;
        }

        auto previous = foreground_color;
        foreground_color = value;
        notify_property_changed(U"foreground_color", previous, foreground_color, &on_foreground_color_changed);
    }

    const font_t &text_control::get_font() const
    {
        return font;
    }

    void text_control::set_font(const font_t &value)
    {
        auto retained = get_retained_owner();
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::font_size_invalid);

        if(font == value)
        {
            return;
        }

        auto previous = font;
        font = value;
        refresh_layout();
        notify_property_changed(U"font", previous, font, &on_font_changed);
    }
}