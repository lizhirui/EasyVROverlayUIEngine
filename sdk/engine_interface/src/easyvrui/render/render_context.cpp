#include "render_context.h"
#include "common/value.h"
#include "common/drawing_validation.h"
#include "control/control.h"
#include "control/text_control.h"
#include "render_style.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace easyvrui
{
    void render_context::draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle, bool)
    {
        draw_screen(screen_id, rectangle);
    }

    void render_context::draw_rich_text(const std::vector<rich_text_t> &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool, horizontal_alignment_t horizontal, vertical_alignment_t)
    {
        u32string text;

        for(const auto &run : value)
        {
            text += run.text;
        }

        draw_text(text, font, rectangle, color, horizontal == horizontal_alignment_t::center);
    }

    using namespace std;

    void render_context::render_control(const control &item)
    {
        item.render(*this);
    }

    void render_context::render_control_overlay(const control &item)
    {
        item.render_overlay(*this);
    }

    render_rectangle_t render_context::get_inset_rectangle(render_rectangle_t rectangle, double left_padding, double right_padding, double top_padding, double bottom_padding)
    {
        validate_drawing_rectangle(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
        validate_drawing_coordinate_list(array<double, 4u>{left_padding, right_padding, top_padding, bottom_padding});
        rectangle.left += min(left_padding, rectangle.width);
        rectangle.top += min(top_padding, rectangle.height);
        rectangle.width = max(0.0, rectangle.width - (left_padding + right_padding));
        rectangle.height = max(0.0, rectangle.height - (top_padding + bottom_padding));
        validate_drawing_rectangle(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
        return rectangle;
    }

    render_rectangle_t render_context::get_inset_rectangle(const control &item, double left_padding, double right_padding) const
    {
        return get_inset_rectangle(get_rectangle(item), left_padding, right_padding);
    }

    void render_context::draw_control(const control &item, bool highlight)
    {
        auto rectangle = get_rectangle(item);
        fill(rectangle, item.get_background_color());

        if(highlight && item.get_enabled())
        {
            bool hover = is_hovered(item);
            bool focus = is_focused(item);

            if(hover)
            {
                fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
            }

            outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
        }
    }

    uint32_t render_context::get_foreground(const text_control &item) const
    {
        auto value = item.get_foreground_color();
        return item.get_enabled() ? value : render_style::get_disabled_color(value);
    }

    void render_context::fill_circle(double center_x, double center_y, double radius, uint32_t color)
    {
        fill_ellipse(center_x, center_y, radius, radius, color);
    }

    void render_context::draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness)
    {
        outline_ellipse(center_x, center_y, radius, radius, color, thickness);
    }
}