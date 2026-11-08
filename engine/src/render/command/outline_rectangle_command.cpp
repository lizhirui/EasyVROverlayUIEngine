#include "outline_rectangle_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>

outline_rectangle_command::outline_rectangle_command(drawing_rectangle_t rectangle, uint32_t color, double thickness) : RECTANGLE(rectangle), COLOR(color), THICKNESS(thickness)
{
}

void outline_rectangle_command::execute(drawing_context &context) const
{
    context.outline_rectangle(*this);
}