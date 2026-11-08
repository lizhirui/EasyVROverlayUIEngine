#include "draw_image_command.h"
#include "drawing_command.h"
#include "render/drawing_context.h"
#include <cstdint>
#include <vector>
#include <utility>

using namespace std;

draw_image_command::draw_image_command(drawing_rectangle_t rectangle, uint64_t image_width, uint64_t image_height, vector<uint8_t> pixel_data, double opacity) : RECTANGLE(rectangle), IMAGE_WIDTH(image_width), IMAGE_HEIGHT(image_height), PIXEL_DATA(move(pixel_data)), OPACITY(opacity)
{
}

void draw_image_command::execute(drawing_context &context) const
{
    context.draw_image(*this);
}