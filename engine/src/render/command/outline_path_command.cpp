#include "outline_path_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>
#include <utility>

using namespace std;

outline_path_command::outline_path_command(drawing_path_t path, uint32_t color, double thickness) : PATH(move(path)), COLOR(color), THICKNESS(thickness)
{
}

void outline_path_command::execute(drawing_context &context) const
{
    context.outline_path(*this);
}