#include "fill_rectangle_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>

fill_rectangle_command::fill_rectangle_command(drawing_rectangle_t rectangle, uint32_t color) : RECTANGLE(rectangle), COLOR(color)
{
}

void fill_rectangle_command::execute(drawing_context &context) const
{
    context.fill_rectangle(*this);
}