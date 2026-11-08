#include "draw_text_command.h"
#include "drawing_command.h"
#include "common/value.h"
#include "render/drawing_context.h"
#include <cstdint>
#include <string>
#include <utility>

using namespace std;

draw_text_command::draw_text_command(drawing_rectangle_t rectangle, u32string text, font_t font, uint32_t color, bool center) : RECTANGLE(rectangle), TEXT(move(text)), FONT(move(font)), COLOR(color), CENTER(center)
{
}

void draw_text_command::execute(drawing_context &context) const
{
    context.draw_text(*this);
}