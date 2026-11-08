#include "fill_path_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>
#include <utility>

using namespace std;

fill_path_command::fill_path_command(drawing_path_t path, uint32_t color) : PATH(move(path)), COLOR(color)
{
}

void fill_path_command::execute(drawing_context &context) const
{
    context.fill_path(*this);
}