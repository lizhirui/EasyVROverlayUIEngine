#pragma once

#include "kana_decoder.h"
#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <string>

class preedit_label : public easyvrui::label
{
    private:
        static constexpr double CARET_THICKNESS = 1.0;
        static constexpr double UNDERLINE_THICKNESS = 1.0;
        static constexpr double UNDERLINE_GAP = 1.0;
        static constexpr double DASH_LENGTH = 3.0;
        static constexpr double DASH_GAP = 2.0;
        std::vector<std::pair<size_t, size_t>> confirmed_range_list;
        size_t cursor = 0u;
        size_t active_start = 0u;
        size_t active_length = 0u;
        bool underline_active = false;
        bool show_caret = false;
        mutable double scroll_offset = 0.0;

        void draw_active_underline(easyvrui::render_context &context, const easyvrui::render_rectangle_t &inside, double text_left, double text_bottom, uint32_t foreground) const;

    protected:
        void render(easyvrui::render_context &context) const override;

    public:
        explicit preedit_label(const std::u32string &name);
        virtual void set_context(const input_context_t &context, const std::u32string &empty_text);
};