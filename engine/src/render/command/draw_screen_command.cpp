#include "draw_screen_command.h"
#include "render/drawing_context.h"
#include <cstdint>

draw_screen_command::draw_screen_command(drawing_rectangle_t rectangle, uint64_t screen_id, bool accept_pointer) : RECTANGLE(rectangle), SCREEN_ID(screen_id), ACCEPT_POINTER(accept_pointer)
{
}

void draw_screen_command::execute(drawing_context &context) const
{
    context.draw_screen(*this);
}