#pragma once

#include "drawing_command.h"
#include <cstdint>

class draw_screen_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const uint64_t SCREEN_ID;

        draw_screen_command(drawing_rectangle_t rectangle, uint64_t screen_id);
        void execute(drawing_context &context) const override;
};