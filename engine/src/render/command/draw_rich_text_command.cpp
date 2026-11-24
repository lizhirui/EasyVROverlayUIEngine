#include "draw_rich_text_command.h"
#include "../drawing_context.h"
#include <utility>

using namespace std;

draw_rich_text_command::draw_rich_text_command(drawing_rectangle_t rectangle, font_t font, uint32_t foreground_color, bool multiline, horizontal_alignment_t horizontal, vertical_alignment_t vertical, vector<rich_text_t> rich_text_list) : RECTANGLE(rectangle), FONT(move(font)), FOREGROUND_COLOR(foreground_color), MULTILINE(multiline), HORIZONTAL_ALIGNMENT(horizontal), VERTICAL_ALIGNMENT(vertical), RICH_TEXT_LIST(move(rich_text_list))
{
}

void draw_rich_text_command::execute(drawing_context &context) const
{
    context.draw_rich_text(*this);
}