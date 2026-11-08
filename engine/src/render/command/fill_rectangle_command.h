#pragma once

#include "drawing_command.h"
#include <cstdint>

class fill_rectangle_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const uint32_t COLOR;

        fill_rectangle_command(drawing_rectangle_t rectangle, uint32_t color);
        void execute(drawing_context &context) const override;
};