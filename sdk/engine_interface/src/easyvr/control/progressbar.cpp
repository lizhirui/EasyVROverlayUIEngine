#include "progressbar.h"
#include "common/error.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    progressbar::progressbar(const u32string &name) : control(name, U"progressbar")
    {
    }

    int64_t progressbar::get_minimum() const
    {
        return minimum;
    }

    void progressbar::set_minimum(int64_t next)
    {
        REQUIRE(next < maximum, error_key_t::property_type_mismatch, "minimum");
        auto change = get_change_guard();
        minimum = next;
        value = clamp(value, minimum, maximum);
    }

    int64_t progressbar::get_maximum() const
    {
        return maximum;
    }

    void progressbar::set_maximum(int64_t next)
    {
        REQUIRE(next > minimum, error_key_t::property_type_mismatch, "maximum");
        auto change = get_change_guard();
        maximum = next;
        value = clamp(value, minimum, maximum);
    }

    int64_t progressbar::get_value() const
    {
        return value;
    }

    void progressbar::set_value(int64_t next)
    {
        auto change = get_change_guard();
        value = clamp(next, minimum, maximum);
    }

    void progressbar::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        uint64_t span = static_cast<uint64_t>(maximum) - static_cast<uint64_t>(minimum);
        uint64_t offset = static_cast<uint64_t>(value) - static_cast<uint64_t>(minimum);
        double fraction = static_cast<double>(offset) / static_cast<double>(span);
        render_rectangle_t filled{rectangle.left, rectangle.top, rectangle.width * fraction, rectangle.height};
        context.fill(filled, get_enabled() ? render_style::FOCUSED_OUTLINE_COLOR : render_style::get_disabled_color(render_style::FOCUSED_OUTLINE_COLOR));
        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
    }

    void progressbar::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        control::get_property_container(result);
    }

    void progressbar::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            int64_t next_minimum = property_map.contains(U"minimum") ? property_map.get_property<int64_t>(U"minimum") : minimum;
            int64_t next_maximum = property_map.contains(U"maximum") ? property_map.get_property<int64_t>(U"maximum") : maximum;

            if(property_map.contains(U"minimum") || property_map.contains(U"maximum"))
            {
                REQUIRE(next_minimum < next_maximum, error_key_t::property_type_mismatch, "minimum/maximum");

                if(next_minimum >= maximum)
                {
                    set_maximum(next_maximum);
                    set_minimum(next_minimum);
                }
                else
                {
                    set_minimum(next_minimum);
                    set_maximum(next_maximum);
                }
            }
        });

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void progressbar::process_property_change(event_data_t &event)
    {
        control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"minimum")
        {
            on_minimum_changed.call(*this, event);
        }

        if(key == U"maximum")
        {
            on_maximum_changed.call(*this, event);
        }

        if(key == U"value")
        {
            on_value_changed.call(*this, event);
        }
    }
}