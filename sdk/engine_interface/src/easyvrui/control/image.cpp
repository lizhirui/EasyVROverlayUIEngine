#include "image.h"
#include "drawing_image.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>

namespace easyvrui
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
        auto retained_owner = get_retained_owner();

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
        auto retained_owner = get_retained_owner();

        if(stretch_mode == value)
        {
            return;
        }

        property_value previous = stretch_mode;
        stretch_mode = value;
        notify_property_changed(U"stretch_mode", previous, stretch_mode, &on_stretch_mode_changed);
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
}