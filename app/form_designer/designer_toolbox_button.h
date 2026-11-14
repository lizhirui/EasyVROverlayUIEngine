#pragma once

#include "easyvr/control/button.h"
#include <functional>
#include <string>

class designer_toolbox_button : public easyvr::button
{
    private:
        static constexpr double PADDING = 8.0;
        static constexpr double ICON_WIDTH = 32.0;
        static constexpr double ICON_HEIGHT = 24.0;
        static constexpr double LABEL_GAP = 10.0;
        std::u32string control_type;

    protected:
        void render(easyvr::render_context &context) const override;
        void render_overlay(easyvr::render_context &context) const override;

    public:
        std::function<void(easyvr::render_context &)> overlay_handler;

        designer_toolbox_button(const std::u32string &name, std::u32string type);
};