#include "screen_toolbar_checkbox.h"
#include <easyvrui/render/render_context.h>
#include <algorithm>

using namespace easyvrui;
using namespace std;

screen_toolbar_checkbox::screen_toolbar_checkbox(const u32string &name) : checkbox(name)
{
}

double screen_toolbar_checkbox::get_horizontal_chrome()
{
    return (MARK_SIZE + MARK_MARGIN) + (TEXT_GAP * 2.0);
}

void screen_toolbar_checkbox::set_density_scale(double value)
{
    if(density_scale != value)
    {
        density_scale = value;
        invalidate();
    }
}

void screen_toolbar_checkbox::render(render_context &context) const
{
    static constexpr double CHECK_START_X = 0.2;
    static constexpr double CHECK_MIDDLE_X = 0.4;
    static constexpr double CHECK_MIDDLE_Y = 0.75;
    static constexpr double CHECK_END_X = 0.82;
    static constexpr double CHECK_END_Y = 0.2;
    auto rectangle = context.get_rectangle(*this);
    context.fill(rectangle, get_background_color());

    if(get_enabled() && context.is_hovered(*this))
    {
        context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
    }

    double margin = MARK_MARGIN * density_scale;
    double gap = TEXT_GAP * density_scale;
    double side = min(MARK_SIZE * density_scale, max(0.0, rectangle.height - (margin * 2.0)));
    render_rectangle_t mark{rectangle.left + margin, rectangle.top + ((rectangle.height - side) * 0.5), side, side};
    uint32_t color = context.get_foreground(*this);
    context.outline(mark, color, render_style::NORMAL_OUTLINE_THICKNESS * density_scale);

    if(get_checked())
    {
        double elbow_x = mark.left + (side * CHECK_MIDDLE_X);
        double elbow_y = mark.top + (side * CHECK_MIDDLE_Y);
        double thickness = render_style::FOCUSED_OUTLINE_THICKNESS * density_scale;
        context.draw_line(mark.left + (side * CHECK_START_X), mark.top + (side * 0.5), elbow_x, elbow_y, color, thickness);
        context.draw_line(elbow_x, elbow_y, mark.left + (side * CHECK_END_X), mark.top + (side * CHECK_END_Y), color, thickness);
    }

    double caption_left = (mark.left + side) + gap;
    render_rectangle_t caption{caption_left, rectangle.top, max(0.0, ((rectangle.left + rectangle.width) - caption_left) - gap), rectangle.height};
    context.draw_text(get_text(), get_font(), caption, color);

    if(context.is_focused(*this))
    {
        context.outline(rectangle, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS * density_scale);
    }
}