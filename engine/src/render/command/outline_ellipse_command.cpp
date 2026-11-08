#include "outline_ellipse_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>

outline_ellipse_command::outline_ellipse_command(drawing_ellipse_t ellipse, uint32_t color, double thickness) : ELLIPSE(ellipse), COLOR(color), THICKNESS(thickness)
{
}

void outline_ellipse_command::execute(drawing_context &context) const
{
    context.outline_ellipse(*this);
}