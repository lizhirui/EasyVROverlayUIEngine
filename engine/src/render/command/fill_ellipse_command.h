#pragma once

#include "drawing_command.h"
#include <cstdint>

class fill_ellipse_command final : public drawing_command
{
    public:
        const drawing_ellipse_t ELLIPSE;
        const uint32_t COLOR;

        fill_ellipse_command(drawing_ellipse_t ellipse, uint32_t color);
        void execute(drawing_context &context) const override;
};