#pragma once

#include "drawing_command.h"
#include <cstdint>

class outline_rounded_rectangle_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const double RADIUS_X;
        const double RADIUS_Y;
        const uint32_t COLOR;
        const double THICKNESS;

        outline_rounded_rectangle_command(drawing_rectangle_t rectangle, double radius_x, double radius_y, uint32_t color, double thickness);
        void execute(drawing_context &context) const override;
};