#pragma once

#include <easyvrui.h>
#include <functional>
#include <string>

class designer_toolbox_button : public easyvrui::button
{
    private:
        static constexpr double PADDING = 8.0;
        static constexpr double ICON_WIDTH = 32.0;
        static constexpr double ICON_HEIGHT = 24.0;
        static constexpr double LABEL_GAP = 10.0;
        std::function<void(easyvrui::render_context &, const easyvrui::render_rectangle_t &)> icon_renderer;

    protected:
        void render(easyvrui::render_context &context) const override;
        void render_overlay(easyvrui::render_context &context) const override;

    public:
        std::function<void(easyvrui::render_context &)> overlay_handler;

        designer_toolbox_button(const std::u32string &name, std::function<void(easyvrui::render_context &, const easyvrui::render_rectangle_t &)> renderer);
};