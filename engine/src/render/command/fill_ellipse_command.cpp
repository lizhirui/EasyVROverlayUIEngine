#include "fill_ellipse_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>

fill_ellipse_command::fill_ellipse_command(drawing_ellipse_t ellipse, uint32_t color) : ELLIPSE(ellipse), COLOR(color)
{
}

void fill_ellipse_command::execute(drawing_context &context) const
{
    context.fill_ellipse(*this);
}