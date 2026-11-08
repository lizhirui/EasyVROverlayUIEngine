#pragma once

#include "drawing_command.h"
#include <cstdint>

class draw_line_command final : public drawing_command
{
    public:
        const double X1;
        const double Y1;
        const double X2;
        const double Y2;
        const uint32_t COLOR;
        const double THICKNESS;

        draw_line_command(double x1, double y1, double x2, double y2, uint32_t color, double thickness);
        void execute(drawing_context &context) const override;
};