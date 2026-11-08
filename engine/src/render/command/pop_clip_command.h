#pragma once

#include "drawing_command.h"

class pop_clip_command final : public drawing_command
{
    public:
        pop_clip_command();
        void execute(drawing_context &context) const override;
};