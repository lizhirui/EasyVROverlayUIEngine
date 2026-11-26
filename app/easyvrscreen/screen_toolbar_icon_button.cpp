#include "screen_toolbar_icon_button.h"
#include <drawing_path.h>
#include <easyvrui/render/render_context.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace easyvrui;
using namespace std;

screen_toolbar_icon_button::screen_toolbar_icon_button(const u32string &name, screen_toolbar_icon_t icon) : button(name), symbol(icon)
{
    set_background_color(IDLE_BACKGROUND_COLOR);
}

void screen_toolbar_icon_button::set_pinned(bool value)
{
    pinned = value;
    set_background_color(pinned ? PIN_ACTIVE_BACKGROUND_COLOR : IDLE_BACKGROUND_COLOR);
}

void screen_toolbar_icon_button::set_density_scale(double value)
{
    if(density_scale != value)
    {
        density_scale = value;
        invalidate();
    }
}

const u32string &screen_toolbar_icon_button::get_hint_text() const
{
    return hint_text;
}

void screen_toolbar_icon_button::set_hint_text(const u32string &value)
{
    hint_text = value;
    invalidate();
}

void screen_toolbar_icon_button::render_pin(render_context &context, double center_x, double center_y, uint32_t color) const
{
    // Outline the head, folded arms and point in a single path around the icon center.
    static constexpr array<array<double, 2u>, 13u> POINT_LIST{{{-5.0, -9.0}, {5.0, -9.0}, {3.0, -6.0}, {3.0, -2.0}, {6.0, 1.0}, {6.0, 3.0}, {1.0, 3.0}, {0.0, 10.0}, {-1.0, 3.0}, {-6.0, 3.0}, {-6.0, 1.0}, {-3.0, -2.0}, {-3.0, -6.0}}};
    drawing_path path;
    bool first = true;

    for(const auto &point : POINT_LIST)
    {
        double x = pinned ? point[0u] : (((point[0u] - point[1u]) * numbers::sqrt2) * 0.5);
        double y = pinned ? point[1u] : (((point[0u] + point[1u]) * numbers::sqrt2) * 0.5);

        if(first)
        {
            path.move_to(center_x + (x * density_scale), center_y + (y * density_scale));
            first = false;
        }
        else
        {
            path.line_to(center_x + (x * density_scale), center_y + (y * density_scale));
        }
    }

    path.close();

    if(pinned)
    {
        context.fill_path(path, color);
    }
    else
    {
        context.outline_path(path, color, ICON_STROKE * density_scale);
    }
}

void screen_toolbar_icon_button::render_power(render_context &context, double center_x, double center_y, uint32_t color) const
{
    // The circle opens at the top around the centered IEC power stroke.
    static constexpr double ARC_RADIUS = 8.0;
    static constexpr double HALF_OPENING_WIDTH = 4.5;
    double radius = ARC_RADIUS * density_scale;
    double half_opening = HALF_OPENING_WIDTH * density_scale;
    double arc_top = center_y + (density_scale - sqrt((radius * radius) - (half_opening * half_opening)));
    drawing_path arc;
    arc.move_to(center_x + half_opening, arc_top).arc_to(center_x - half_opening, arc_top, radius, radius, 0.0, true, true);
    context.outline_path(arc, color, ICON_STROKE * density_scale);
    context.draw_line(center_x, center_y - (10.0 * density_scale), center_x, center_y - density_scale, color, ICON_STROKE * density_scale);
}

void screen_toolbar_icon_button::render(render_context &context) const
{
    static constexpr double BASE_CORNER_RADIUS = 7.0;
    static constexpr double OUTLINE_WIDTH = 1.25;
    static constexpr double HOVER_OUTLINE_WIDTH = 1.75;
    auto rectangle = context.get_rectangle(*this);
    double center_x = rectangle.left + (rectangle.width * 0.5);
    double center_y = rectangle.top + (rectangle.height * 0.5);
    bool hover = get_enabled() && context.is_hovered(*this);
    bool active_pin = (symbol == screen_toolbar_icon_t::pin) && pinned;
    uint32_t background = get_background_color();
    uint32_t foreground = active_pin ? PIN_ACTIVE_ICON_COLOR : IDLE_ICON_COLOR;
    double corner_radius = BASE_CORNER_RADIUS * density_scale;

    if(hover && (symbol == screen_toolbar_icon_t::power))
    {
        background = POWER_HOVER_BACKGROUND_COLOR;
        foreground = POWER_HOVER_ICON_COLOR;
    }
    else if(hover && !active_pin)
    {
        background = PIN_HOVER_BACKGROUND_COLOR;
    }

    context.push_clip(rectangle);
    context.fill_rounded_rectangle(rectangle, corner_radius, corner_radius, background);

    if(active_pin || context.is_focused(*this))
    {
        double stroke = ((active_pin && hover) ? HOVER_OUTLINE_WIDTH : OUTLINE_WIDTH) * density_scale;
        double inset = stroke * 0.5;
        auto outline = render_context::get_inset_rectangle(rectangle, inset, inset, inset, inset);
        context.outline_rounded_rectangle(outline, corner_radius, corner_radius, active_pin ? PIN_ACTIVE_OUTLINE_COLOR : render_style::FOCUSED_OUTLINE_COLOR, stroke);
    }

    if(symbol == screen_toolbar_icon_t::pin)
    {
        render_pin(context, center_x, center_y, foreground);
    }
    else
    {
        render_power(context, center_x, center_y, foreground);
    }

    context.pop_clip();
}

void screen_toolbar_icon_button::render_overlay(render_context &context) const
{
    if((hint_text.empty() || !get_enabled()) || !context.is_hovered(*this))
    {
        return;
    }

    static constexpr uint32_t HINT_BACKGROUND_COLOR = 0x141e2dffu;
    static constexpr uint32_t HINT_FOREGROUND_COLOR = 0xf1f5f9ffu;
    static constexpr double HINT_HEIGHT = 22.0;
    static constexpr double HINT_PADDING = 7.0;
    static constexpr double HINT_GAP = 2.0;
    static constexpr double HINT_RADIUS = 4.0;
    auto panel = dynamic_cast<const control *>(get_parent());

    if(!panel)
    {
        return;
    }

    auto bounds = context.get_rectangle(*panel);
    auto anchor = context.get_rectangle(*this);
    font_t face;
    face.size = static_cast<uint64_t>(round(static_cast<double>(face.size) * density_scale));
    double padding = HINT_PADDING * density_scale;
    double radius = HINT_RADIUS * density_scale;
    double width = min(bounds.width, ceil(context.measure(hint_text, face) + ((padding * 2.0) + density_scale)));
    double band = round((HINT_GAP + HINT_HEIGHT) * density_scale);
    double height = band - round(HINT_GAP * density_scale);
    double top = bounds.top - band;

    if((width <= (padding * 2.0)) || (top < 0.0))
    {
        return;
    }

    double left = clamp(anchor.left + ((anchor.width - width) * 0.5), bounds.left, (bounds.left + bounds.width) - width);
    render_rectangle_t hint{left, top, width, height};
    context.push_clip(hint);
    context.fill_rounded_rectangle(hint, radius, radius, HINT_BACKGROUND_COLOR);
    context.draw_text(hint_text, face, render_context::get_inset_rectangle(hint, padding, padding), HINT_FOREGROUND_COLOR, true);
    context.pop_clip();
}