#pragma once

#include "common/value.h"
#include <vector>

namespace easyvrui
{
    class control;
    class render_context;

    class hover_tip
    {
        private:
            static constexpr double TEXT_PADDING = 8.0;
            static constexpr double TARGET_GAP = 6.0;
            static constexpr double LINE_HEIGHT_SCALE = 1.35;
            static constexpr uint32_t BACKGROUND_COLOR = 0x182534ffu;

            static std::vector<u32string> get_line_list(render_context &context, const u32string &value, const font_t &face, double width, size_t maximum_line_count);

        public:
            static void render_tip(render_context &context, const control &target, const u32string &value);
    };
}