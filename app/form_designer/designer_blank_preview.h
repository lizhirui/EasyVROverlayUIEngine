#pragma once

#include <easyvrui.h>
#include <cstdint>
#include <string>

class designer_blank_preview : public easyvrui::blank
{
    private:
        static constexpr uint32_t BACKGROUND_COLOR = 0x000000ffu;

    protected:
        void render(easyvrui::render_context &context) const override;

    public:
        explicit designer_blank_preview(const std::u32string &name);
        static void render_placeholder(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle);
        bool get_visible() const override;
};