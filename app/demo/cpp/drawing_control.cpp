#include "drawing_control.h"
#include "drawing_path.h"
#include "easyvr/render/render_context.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using namespace std;
using namespace easyvr;

drawing_control::drawing_control(const u32string &name) : control(name), image(IMAGE_WIDTH, IMAGE_HEIGHT, vector<uint8_t>(IMAGE_PIXEL_DATA.begin(), IMAGE_PIXEL_DATA.end()))
{
}

void drawing_control::render(render_context &context) const
{
    control::render(context);
    auto rectangle = context.get_rectangle(*this);
    context.push_clip(rectangle);
    render_rectangle_t inset_rectangle{rectangle.left + INSET, rectangle.top + INSET, max(0.0, rectangle.width - (INSET * 2.0)), max(0.0, rectangle.height - (INSET * 2.0))};
    context.fill_rounded_rectangle(inset_rectangle, CORNER_RADIUS, CORNER_RADIUS, BACKGROUND_COLOR);
    context.outline_rounded_rectangle(inset_rectangle, CORNER_RADIUS, CORNER_RADIUS, BORDER_COLOR);
    context.fill_ellipse(rectangle.left + ELLIPSE_CENTER[0u], rectangle.top + ELLIPSE_CENTER[1u], ELLIPSE_RADIUS_PAIR[0u], ELLIPSE_RADIUS_PAIR[1u], ELLIPSE_FILL_COLOR);
    context.outline_ellipse(rectangle.left + ELLIPSE_CENTER[0u], rectangle.top + ELLIPSE_CENTER[1u], ELLIPSE_RADIUS_PAIR[0u], ELLIPSE_RADIUS_PAIR[1u], ELLIPSE_OUTLINE_COLOR);
    context.fill_circle(rectangle.left + CIRCLE_CENTER[0u], rectangle.top + CIRCLE_CENTER[1u], CIRCLE_RADIUS, CIRCLE_FILL_COLOR);
    context.draw_circle(rectangle.left + CIRCLE_CENTER[0u], rectangle.top + CIRCLE_CENTER[1u], CIRCLE_RADIUS, CIRCLE_OUTLINE_COLOR);
    context.draw_image(image, render_rectangle_t{rectangle.left + IMAGE_ORIGIN[0u], rectangle.top + IMAGE_ORIGIN[1u], IMAGE_EXTENT, IMAGE_EXTENT}, IMAGE_OPACITY);
    drawing_path path;
    path.set_fill_rule(drawing_fill_rule_t::even_odd);
    path.move_to(rectangle.left + PATH_START[0u], rectangle.top + PATH_START[1u]);
    path.line_to(rectangle.left + PATH_LINE_END[0u], rectangle.top + PATH_LINE_END[1u]);
    path.quadratic_to(rectangle.left + PATH_QUADRATIC_CONTROL[0u], rectangle.top + PATH_QUADRATIC_CONTROL[1u], rectangle.left + PATH_QUADRATIC_END[0u], rectangle.top + PATH_QUADRATIC_END[1u]);
    path.cubic_to(rectangle.left + PATH_CUBIC_FIRST_CONTROL[0u], rectangle.top + PATH_CUBIC_FIRST_CONTROL[1u], rectangle.left + PATH_CUBIC_SECOND_CONTROL[0u], rectangle.top + PATH_CUBIC_SECOND_CONTROL[1u], rectangle.left + PATH_CUBIC_END[0u], rectangle.top + PATH_CUBIC_END[1u]);
    path.arc_to(rectangle.left + PATH_START[0u], rectangle.top + PATH_START[1u], PATH_ARC_RADIUS_PAIR[0u], PATH_ARC_RADIUS_PAIR[1u], PATH_ARC_ROTATION, true, false);
    path.close();
    context.fill_path(path, PATH_FILL_COLOR);
    context.outline_path(path, PATH_OUTLINE_COLOR);
    context.pop_clip();
}