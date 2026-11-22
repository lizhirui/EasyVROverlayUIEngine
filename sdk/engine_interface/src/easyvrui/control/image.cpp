#include "image.h"
#include "easyvrui/common/require.h"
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
        set_background_color(0u);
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
        event_args_t event;
        on_source_changed.call(*this, event);

        if(!source)
        {
            event_args_t unavailable;
            on_source_unavailable.call(*this, unavailable);
        }
    }

    image_stretch_mode_t image::get_stretch_mode() const
    {
        return stretch_mode;
    }

    void image::set_stretch_mode(image_stretch_mode_t value)
    {
        REQUIRE(((value == image_stretch_mode_t::fill) || (value == image_stretch_mode_t::contain)) || ((value == image_stretch_mode_t::cover) || (value == image_stretch_mode_t::none)), error_key_t::property_type_mismatch, "stretch_mode");
        auto retained_owner = get_retained_owner();

        if(stretch_mode == value)
        {
            return;
        }

        auto previous = stretch_mode;
        stretch_mode = value;
        notify_property_changed(U"stretch_mode", static_cast<int32_t>(previous), static_cast<int32_t>(stretch_mode), &on_stretch_mode_changed);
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

            if(stretch_mode == image_stretch_mode_t::none)
            {
                target.width = source_width;
                target.height = source_height;
            }
            else if(stretch_mode != image_stretch_mode_t::fill)
            {
                double horizontal_scale = rectangle.width / source_width;
                double vertical_scale = rectangle.height / source_height;
                double scale = (stretch_mode == image_stretch_mode_t::cover) ? max(horizontal_scale, vertical_scale) : min(horizontal_scale, vertical_scale);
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