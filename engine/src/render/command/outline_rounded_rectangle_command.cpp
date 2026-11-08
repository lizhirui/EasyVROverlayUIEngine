#include "outline_rounded_rectangle_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>

outline_rounded_rectangle_command::outline_rounded_rectangle_command(drawing_rectangle_t rectangle, double radius_x, double radius_y, uint32_t color, double thickness) : RECTANGLE(rectangle), RADIUS_X(radius_x), RADIUS_Y(radius_y), COLOR(color), THICKNESS(thickness)
{
}

void outline_rounded_rectangle_command::execute(drawing_context &context) const
{
    context.outline_rounded_rectangle(*this);
}