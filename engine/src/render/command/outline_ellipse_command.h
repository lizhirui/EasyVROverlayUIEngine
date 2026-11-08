#pragma once

#include "drawing_command.h"
#include <cstdint>

class outline_ellipse_command final : public drawing_command
{
    public:
        const drawing_ellipse_t ELLIPSE;
        const uint32_t COLOR;
        const double THICKNESS;

        outline_ellipse_command(drawing_ellipse_t ellipse, uint32_t color, double thickness);
        void execute(drawing_context &context) const override;
};