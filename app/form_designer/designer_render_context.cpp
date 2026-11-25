#include "designer_render_context.h"
#include "designer_error.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

using namespace std;
using namespace easyvrui;

class designer_render_context::scroll_access : public scrollpanel
{
    public:
        using scrollpanel::get_clipped_rectangle;
        using scrollpanel::get_horizontal_scroll_offset;
        using scrollpanel::get_unclipped_rectangle;
        using scrollpanel::get_vertical_scroll_offset;
        using scrollpanel::get_viewport_rectangle;
        using scrollpanel::set_horizontal_scroll_offset;
        using scrollpanel::set_vertical_scroll_offset;
};

class designer_render_context::menu_access : public menubar
{
    public:
        using menubar::get_item_rectangle;
};

class designer_render_context::window_access : public window
{
    public:
        using window::get_client_rectangle;
        using window::get_menu_area_rectangle;
};

class designer_render_context::pointer_access : public control
{
    public:
        using control::cancel_pointer_capture;
};

render_rectangle_t designer_render_context::get_unclipped_rectangle(const control &item)
{
    return scroll_access::get_unclipped_rectangle(item);
}

rectangle_t designer_render_context::get_clipped_rectangle(const control &item)
{
    return scroll_access::get_clipped_rectangle(item);
}

render_rectangle_t designer_render_context::get_viewport_rectangle(const scrollpanel &item, const render_rectangle_t &rectangle)
{
    return (item.*(&scroll_access::get_viewport_rectangle))(rectangle);
}

void designer_render_context::restore_scroll_position(scrollpanel &item, const scrollpanel &previous)
{
    (item.*(&scroll_access::set_horizontal_scroll_offset))((previous.*(&scroll_access::get_horizontal_scroll_offset))());
    (item.*(&scroll_access::set_vertical_scroll_offset))((previous.*(&scroll_access::get_vertical_scroll_offset))());
}

render_rectangle_t designer_render_context::get_menu_item_rectangle(const menubar &menu, const menuitem &item)
{
    return (menu.*(&menu_access::get_item_rectangle))(item);
}

render_rectangle_t designer_render_context::get_menu_area_rectangle(const window &item)
{
    return (item.*(&window_access::get_menu_area_rectangle))();
}

render_rectangle_t designer_render_context::get_client_rectangle(const window &item)
{
    return (item.*(&window_access::get_client_rectangle))();
}

void designer_render_context::cancel_pointer_capture(control &item, const u32string &hand)
{
    (item.*(&pointer_access::cancel_pointer_capture))(hand);
}

render_rectangle_t designer_render_context::transform_rectangle(render_rectangle_t rectangle) const
{
    return render_rectangle_t{left + (rectangle.left * zoom), top + (rectangle.top * zoom), rectangle.width * zoom, rectangle.height * zoom};
}

drawing_path designer_render_context::transform_path(const drawing_path &path) const
{
    drawing_path result;
    result.set_fill_rule(path.get_fill_rule());

    for(const auto &segment : path.get_segment_list())
    {
        const auto &value = segment.value_list;

        switch(segment.operation)
        {
            case drawing_path_operation_t::move:
            {
                result.move_to(left + (value[0u] * zoom), top + (value[1u] * zoom));
                break;
            }

            case drawing_path_operation_t::line:
            {
                result.line_to(left + (value[0u] * zoom), top + (value[1u] * zoom));
                break;
            }

            case drawing_path_operation_t::quadratic:
            {
                result.quadratic_to(left + (value[0u] * zoom), top + (value[1u] * zoom), left + (value[2u] * zoom), top + (value[3u] * zoom));
                break;
            }

            case drawing_path_operation_t::cubic:
            {
                result.cubic_to(left + (value[0u] * zoom), top + (value[1u] * zoom), left + (value[2u] * zoom), top + (value[3u] * zoom), left + (value[4u] * zoom), top + (value[5u] * zoom));
                break;
            }

            case drawing_path_operation_t::arc:
            {
                result.arc_to(left + (value[0u] * zoom), top + (value[1u] * zoom), value[2u] * zoom, value[3u] * zoom, value[4u], segment.clockwise, segment.large_arc);
                break;
            }

            case drawing_path_operation_t::close:
            {
                result.close();
                break;
            }
        }
    }

    return result;
}

void designer_render_context::render_container(const control &item)
{
    if(!item.get_visible())
    {
        return;
    }

    render_context::render_control(item);

    if(auto container = dynamic_cast<const container_control *>(&item))
    {
        auto rectangle = get_rectangle(item);

        if(auto panel = dynamic_cast<const scrollpanel *>(&item))
        {
            rectangle = get_viewport_rectangle(*panel, rectangle);
        }

        push_clip(rectangle);

        for(auto child : container->get_active_item_list())
        {
            render_container(*child);
        }

        pop_clip();
    }

    render_context::render_control_overlay(item);
}

designer_render_context::designer_render_context(render_context &target, double left, double top, double zoom, u32string screen_text) : target(target), left(left), top(top), zoom(zoom), screen_text(move(screen_text))
{
}

designer_render_context::~designer_render_context()
{
    while(clip_depth > 0u)
    {
        target.pop_clip();
        clip_depth--;
    }
}

render_rectangle_t designer_render_context::get_rectangle(const control &item) const
{
    return get_unclipped_rectangle(item);
}

render_rectangle_t designer_render_context::get_popup_rectangle(const item_control &item) const
{
    return get_rectangle(item);
}

bool designer_render_context::is_hovered(const control &) const
{
    return false;
}

bool designer_render_context::is_hovered(const control &, const render_rectangle_t &) const
{
    return false;
}

bool designer_render_context::is_focused(const control &) const
{
    return false;
}

bool designer_render_context::is_blinking() const
{
    return false;
}

bool designer_render_context::is_active(const window &) const
{
    return true;
}

bool designer_render_context::is_blocked(const window &) const
{
    return false;
}

bool designer_render_context::is_close_button_hovered(const window &) const
{
    return false;
}

int64_t designer_render_context::get_hovered_item(const item_control &) const
{
    return -1;
}

double designer_render_context::measure(const u32string &text, const font_t &font)
{
    return target.measure(text, font);
}

void designer_render_context::fill(const render_rectangle_t &rectangle, uint32_t color)
{
    target.fill(transform_rectangle(rectangle), color);
}

void designer_render_context::outline(const render_rectangle_t &rectangle, uint32_t color, double thickness)
{
    target.outline(transform_rectangle(rectangle), color, thickness * zoom);
}

void designer_render_context::draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness)
{
    target.draw_line(left + (x1 * zoom), top + (y1 * zoom), left + (x2 * zoom), top + (y2 * zoom), color, thickness * zoom);
}

void designer_render_context::draw_text(const u32string &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool center)
{
    auto scaled = font;
    double size = nearbyint(static_cast<double>(font.size) * zoom);
    scaled.size = (size >= static_cast<double>(numeric_limits<uint64_t>::max())) ? numeric_limits<uint64_t>::max() : max(uint64_t{1u}, static_cast<uint64_t>(size));
    target.draw_text(value, scaled, transform_rectangle(rectangle), color, center);
}

void designer_render_context::draw_rich_text(const vector<rich_text_t> &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool multiline, horizontal_alignment_t horizontal, vertical_alignment_t vertical)
{
    auto scale_size = [this](uint64_t size)
    {
        return max(uint64_t{1u}, convert_to_design_coordinate(static_cast<double>(size) * zoom));
    };

    auto face = font;
    face.size = scale_size(face.size);
    auto run_list = value;

    for(auto &run : run_list)
    {
        if(run.font.size)
        {
            run.font.size = scale_size(*run.font.size);
        }
    }

    target.draw_rich_text(run_list, face, transform_rectangle(rectangle), color, multiline, horizontal, vertical);
}

void designer_render_context::push_clip(const render_rectangle_t &rectangle)
{
    target.push_clip(transform_rectangle(rectangle));
    clip_depth++;
}

void designer_render_context::pop_clip()
{
    if(clip_depth > 0u)
    {
        target.pop_clip();
        clip_depth--;
    }
}

void designer_render_context::render_control_list(const window &item)
{
    for(auto child : item.get_active_item_list())
    {
        if(child != item.get_menu().get())
        {
            render_container(*child);
        }
    }
}

void designer_render_context::render_overlay_list(const window &)
{
}

void designer_render_context::fill_ellipse(double x, double y, double radius_x, double radius_y, uint32_t color)
{
    target.fill_ellipse(left + (x * zoom), top + (y * zoom), radius_x * zoom, radius_y * zoom, color);
}

void designer_render_context::outline_ellipse(double x, double y, double radius_x, double radius_y, uint32_t color, double thickness)
{
    target.outline_ellipse(left + (x * zoom), top + (y * zoom), radius_x * zoom, radius_y * zoom, color, thickness * zoom);
}

void designer_render_context::fill_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color)
{
    target.fill_rounded_rectangle(transform_rectangle(rectangle), radius_x * zoom, radius_y * zoom, color);
}

void designer_render_context::outline_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness)
{
    target.outline_rounded_rectangle(transform_rectangle(rectangle), radius_x * zoom, radius_y * zoom, color, thickness * zoom);
}

void designer_render_context::draw_image(const drawing_image &image, const render_rectangle_t &rectangle, double opacity)
{
    target.draw_image(image, transform_rectangle(rectangle), opacity);
}

void designer_render_context::draw_screen(uint64_t, const render_rectangle_t &rectangle)
{
    fill(rectangle, SCREEN_BACKGROUND);
    draw_text(screen_text, font_t{}, rectangle, SCREEN_FOREGROUND, true);
}

void designer_render_context::fill_path(const drawing_path &path, uint32_t color)
{
    target.fill_path(transform_path(path), color);
}

void designer_render_context::outline_path(const drawing_path &path, uint32_t color, double thickness)
{
    target.outline_path(transform_path(path), color, thickness * zoom);
}

void designer_render_context::render_window(const window &item)
{
    uint32_t background = item.get_background_color();

    if((background & render_style::COLOR_ALPHA_MASK) != 0u)
    {
        fill(get_rectangle(item), background);
    }

    render_context::render_control(item);
}