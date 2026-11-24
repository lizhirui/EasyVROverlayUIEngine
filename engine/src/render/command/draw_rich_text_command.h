#pragma once

#include "drawing_command.h"
#include "common/value.h"
#include <cstdint>
#include <vector>

class draw_rich_text_command final : public drawing_command
{
    public:
        const drawing_rectangle_t RECTANGLE;
        const font_t FONT;
        const uint32_t FOREGROUND_COLOR;
        const bool MULTILINE;
        const horizontal_alignment_t HORIZONTAL_ALIGNMENT;
        const vertical_alignment_t VERTICAL_ALIGNMENT;
        const std::vector<rich_text_t> RICH_TEXT_LIST;

        draw_rich_text_command(drawing_rectangle_t rectangle, font_t font, uint32_t foreground_color, bool multiline, horizontal_alignment_t horizontal, vertical_alignment_t vertical, std::vector<rich_text_t> rich_text_list);
        void execute(drawing_context &context) const override;
};