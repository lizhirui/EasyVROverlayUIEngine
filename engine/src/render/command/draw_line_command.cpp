#include "draw_line_command.h"
#include "render/drawing_context.h"
#include <cstdint>

draw_line_command::draw_line_command(double x1, double y1, double x2, double y2, uint32_t color, double thickness) : X1(x1), Y1(y1), X2(x2), Y2(y2), COLOR(color), THICKNESS(thickness)
{
}

void draw_line_command::execute(drawing_context &context) const
{
    context.draw_line(*this);
}