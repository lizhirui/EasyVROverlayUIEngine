#pragma once

#include "drawing_command.h"
#include <cstdint>

class outline_rectangle_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const uint32_t COLOR;
        const double THICKNESS;

        outline_rectangle_command(drawing_rectangle_t rectangle, uint32_t color, double thickness);
        void execute(drawing_context &context) const override;
};