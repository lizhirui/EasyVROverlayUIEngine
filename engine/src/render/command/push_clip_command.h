#pragma once

#include "drawing_command.h"

class push_clip_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;

        explicit push_clip_command(drawing_rectangle_t rectangle);
        void execute(drawing_context &context) const override;
};