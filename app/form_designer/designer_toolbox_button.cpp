#include "designer_toolbox_button.h"
#include "designer_toolbox_icon.h"
#include "designer_render_context.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/render/render_context.h"
#include "easyvr/render/render_style.h"
#include <algorithm>
#include <utility>

using namespace std;
using namespace easyvr;

designer_toolbox_button::designer_toolbox_button(const u32string &name, u32string type) : button(name), control_type(move(type))
{
    set_font(font_t{});
}

void designer_toolbox_button::render(render_context &context) const
{
    auto full = scrollpanel::get_unclipped_rectangle(*this);
    auto visible_rectangle = scrollpanel::get_clipped_rectangle(*this);
    render_rectangle_t row_clip_rectangle{static_cast<double>(visible_rectangle.left), static_cast<double>(visible_rectangle.top), static_cast<double>(visible_rectangle.width), static_cast<double>(visible_rectangle.height)};
    designer_render_context clipped(context, 0.0, 0.0, 1.0, {});
    clipped.push_clip(row_clip_rectangle);
    clipped.fill(full, get_background_color());
    bool hover = get_enabled() && context.is_hovered(*this);

    if(hover)
    {
        clipped.fill(full, render_style::HOVER_OVERLAY_COLOR);
    }

    designer_toolbox_icon::render_control(clipped, control_type, render_rectangle_t{full.left + PADDING, full.top + ((full.height - ICON_HEIGHT) * 0.5), ICON_WIDTH, ICON_HEIGHT});
    double label_left = ((full.left + PADDING) + ICON_WIDTH) + LABEL_GAP;
    render_rectangle_t label_rectangle{label_left, full.top, max(0.0, ((full.left + full.width) - PADDING) - label_left), full.height};
    auto label_text = get_text();

    if(clipped.measure(label_text, get_font()) > label_rectangle.width)
    {
        const u32string ELLIPSIS = U"\u2026";

        while(!label_text.empty() && (clipped.measure(label_text + ELLIPSIS, get_font()) > label_rectangle.width))
        {
            label_text.pop_back();
        }

        label_text = (clipped.measure(ELLIPSIS, get_font()) <= label_rectangle.width) ? (label_text + ELLIPSIS) : u32string{};
    }

    clipped.push_clip(label_rectangle);
    clipped.draw_text(label_text, get_font(), label_rectangle, get_foreground_color(), false);
    clipped.pop_clip();
    bool focus = context.is_focused(*this);
    clipped.outline(full, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
}

void designer_toolbox_button::render_overlay(render_context &context) const
{
    if(overlay_handler)
    {
        overlay_handler(context);
    }
}