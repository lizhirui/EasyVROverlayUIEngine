#include "toolbutton.h"
#include "tooltip.h"
#include "drawing_image.h"
#include "render/render_context.h"
#include <algorithm>
#include <string_view>
#include <utility>

namespace easyvr
{
    using namespace std;

    toolbutton::toolbutton(const u32string &name) : button(name, U"toolbutton")
    {
    }

    const shared_ptr<const drawing_image> &toolbutton::get_icon_source() const
    {
        return icon_source;
    }

    void toolbutton::set_icon_source(shared_ptr<const drawing_image> value)
    {
        get_runtime();

        if(icon_source != value)
        {
            icon_source = move(value);
            invalidate();
            event_data_t event{*this, {}, U"icon_source_changed"};
            on_icon_source_changed.call(*this, event);
        }
    }

    const u32string &toolbutton::get_tooltip_text() const
    {
        return tooltip_text;
    }

    void toolbutton::set_tooltip_text(const u32string &value)
    {
        auto change = get_change_guard();
        tooltip_text = value;
    }

    void toolbutton::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        bool interactive = get_enabled();
        auto ancestor = dynamic_cast<const control *>(get_parent());

        while(ancestor)
        {
            interactive = interactive && ancestor->get_enabled();
            ancestor = dynamic_cast<const control *>(ancestor->get_parent());
        }

        bool hover = interactive && context.is_hovered(*this);
        bool focus = interactive && context.is_focused(*this);
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        double width = max(0.0, rectangle.width - (ICON_PADDING * 2.0));
        double height = max(0.0, rectangle.height - (ICON_PADDING * 2.0));

        if(icon_source && ((width > 0.0) && (height > 0.0)))
        {
            double source_width = static_cast<double>(icon_source->get_width());
            double source_height = static_cast<double>(icon_source->get_height());
            double scale = min(width / source_width, height / source_height);
            double icon_width = source_width * scale;
            double icon_height = source_height * scale;
            context.draw_image(*icon_source, {rectangle.left + ((rectangle.width - icon_width) * 0.5), rectangle.top + ((rectangle.height - icon_height) * 0.5), icon_width, icon_height}, interactive ? 1.0 : DISABLED_OPACITY);
        }

        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }

    void toolbutton::render_overlay(render_context &context) const
    {
        tooltip::render_tip(context, *this, tooltip_text, get_font(), get_foreground_color(), tooltip::BACKGROUND_COLOR);
    }

    void toolbutton::get_property_container(property_container &result) const
    {
        button::get_property_container(result);

        visit_property_table([&](u32string_view name, auto getter, auto)
        {
            get_registered_property(*this, result, name, getter);
        });
    }

    void toolbutton::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        button::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, name, getter, setter);
            });
        });
    }
}