#include "pop_clip_command.h"
#include "render/drawing_context.h"

pop_clip_command::pop_clip_command() = default;

void pop_clip_command::execute(drawing_context &context) const
{
    context.pop_clip();
}