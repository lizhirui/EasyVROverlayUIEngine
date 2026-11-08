#include "text_control.h"
#include "common/value.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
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
        auto change = get_change_guard();
        foreground_color = value;
    }

    const font_t &text_control::get_font() const
    {
        return font;
    }

    void text_control::set_font(const font_t &value)
    {
        auto change = get_change_guard();
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::font_size_invalid);
        font = value;
    }

    void text_control::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        control::get_property_container(result);
    }

    void text_control::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void text_control::process_property_change(event_data_t &event)
    {
        control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"foreground_color")
        {
            on_foreground_color_changed.call(*this, event);
        }

        if(key == U"font")
        {
            on_font_changed.call(*this, event);
        }
    }
}