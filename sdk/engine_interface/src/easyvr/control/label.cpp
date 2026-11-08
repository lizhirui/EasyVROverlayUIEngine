#include "label.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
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
        auto change = get_change_guard();
        text = value;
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

    void label::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void label::set_property_container(const property_container &property_map, property_error_list_t *error_list)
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

    void label::process_property_change(event_data_t &event)
    {
        text_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"text")
        {
            on_text_changed.call(*this, event);
        }
    }
}