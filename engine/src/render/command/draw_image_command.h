#pragma once

#include "drawing_command.h"
#include <cstdint>
#include <vector>

class draw_image_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const uint64_t IMAGE_WIDTH;
        const uint64_t IMAGE_HEIGHT;
        const std::vector<uint8_t> PIXEL_DATA;
        const double OPACITY;

        draw_image_command(drawing_rectangle_t rectangle, uint64_t image_width, uint64_t image_height, std::vector<uint8_t> pixel_data, double opacity);
        void execute(drawing_context &context) const override;
};