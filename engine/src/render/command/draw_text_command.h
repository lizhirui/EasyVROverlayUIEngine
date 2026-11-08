#pragma once

#include "drawing_command.h"
#include "common/value.h"
#include <cstdint>
#include <string>

class draw_text_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const std::u32string TEXT;
        const font_t FONT;
        const uint32_t COLOR;
        const bool CENTER;

        draw_text_command(drawing_rectangle_t rectangle, std::u32string text, font_t font, uint32_t color, bool center);
        void execute(drawing_context &context) const override;
};