#pragma once

#include "drawing_command.h"
#include <cstdint>

class outline_path_command final : public drawing_command
{
    public:
        const drawing_path_t PATH;
        const uint32_t COLOR;
        const double THICKNESS;

        outline_path_command(drawing_path_t path, uint32_t color, double thickness);
        void execute(drawing_context &context) const override;
};