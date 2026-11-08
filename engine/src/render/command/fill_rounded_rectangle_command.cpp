#include "fill_rounded_rectangle_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>

fill_rounded_rectangle_command::fill_rounded_rectangle_command(drawing_rectangle_t rectangle, double radius_x, double radius_y, uint32_t color) : RECTANGLE(rectangle), RADIUS_X(radius_x), RADIUS_Y(radius_y), COLOR(color)
{
}

void fill_rounded_rectangle_command::execute(drawing_context &context) const
{
    context.fill_rounded_rectangle(*this);
}