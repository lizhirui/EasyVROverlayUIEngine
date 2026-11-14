#include "image.h"
#include "drawing_image.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    image::image(const u32string &name) : control(name, U"image")
    {
    }

    const shared_ptr<const drawing_image> &image::get_source() const
    {
        return source;
    }

    void image::set_source(shared_ptr<const drawing_image> value)
    {
        get_runtime();

        if(source == value)
        {
            return;
        }

        source = std::move(value);
        invalidate();
        event_data_t event{*this, {}, U"source_changed"};
        on_source_changed.call(*this, event);

        if(!source)
        {
            event_data_t unavailable{*this, {}, U"source_unavailable"};
            on_source_unavailable.call(*this, unavailable);
        }
    }

    const u32string &image::get_stretch_mode() const
    {
        return stretch_mode;
    }

    void image::set_stretch_mode(const u32string &value)
    {
        REQUIRE((((value == MODE_FILL) || (value == MODE_CONTAIN)) || (value == MODE_COVER)) || (value == MODE_NONE), error_key_t::property_type_mismatch, "stretch_mode");
        auto change = get_change_guard();
        stretch_mode = value;
    }

    void image::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());

        if((source && (rectangle.width > 0.0)) && (rectangle.height > 0.0))
        {
            double source_width = static_cast<double>(source->get_width());
            double source_height = static_cast<double>(source->get_height());
            render_rectangle_t target = rectangle;

            if(stretch_mode == MODE_NONE)
            {
                target.width = source_width;
                target.height = source_height;
            }
            else if(stretch_mode != MODE_FILL)
            {
                double horizontal_scale = rectangle.width / source_width;
                double vertical_scale = rectangle.height / source_height;
                double scale = (stretch_mode == MODE_COVER) ? max(horizontal_scale, vertical_scale) : min(horizontal_scale, vertical_scale);
                target.width = source_width * scale;
                target.height = source_height * scale;
                target.left += (rectangle.width - target.width) * 0.5;
                target.top += (rectangle.height - target.height) * 0.5;
            }

            context.push_clip(rectangle);
            context.draw_image(*source, target);
            context.pop_clip();
        }

        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
    }

    void image::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        control::get_property_container(result);
    }

    void image::set_property_container(const property_container &property_map, property_error_list_t *error_list)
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

    void image::process_property_change(event_data_t &event)
    {
        control::process_property_change(event);

        if(event.data.get_property<u32string>(U"property") == U"stretch_mode")
        {
            on_stretch_mode_changed.call(*this, event);
        }
    }
}