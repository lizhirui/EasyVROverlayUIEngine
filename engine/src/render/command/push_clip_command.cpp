#include "push_clip_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"

push_clip_command::push_clip_command(drawing_rectangle_t rectangle) : RECTANGLE(rectangle)
{
}

void push_clip_command::execute(drawing_context &context) const
{
    context.push_clip(*this);
}