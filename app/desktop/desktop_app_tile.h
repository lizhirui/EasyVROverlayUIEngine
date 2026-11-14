#pragma once

#include "easyvr/control/button.h"
#include <cstdint>
#include <memory>
#include <string>

class drawing_image;

class desktop_app_tile : public easyvr::button
{
    private:
        static constexpr double CORNER_RADIUS = 14.0;
        static constexpr double ICON_EDGE = 64.0;
        static constexpr double ICON_TOP_PADDING = 8.0;
        static constexpr double CAPTION_TOP = 78.0;
        static constexpr double CAPTION_HEIGHT = 56.0;
        static constexpr double CAPTION_HORIZONTAL_PADDING = 8.0;
        static constexpr uint32_t FALLBACK_TEXT_COLOR = 0xffffffffu;
        std::shared_ptr<const drawing_image> icon_source;
        uint32_t icon_color = 0x346eaaffu;
        easyvr::font_t icon_font{U"Segoe UI", 30u, true, false};

    protected:
        void render(easyvr::render_context &context) const override;

    public:
        explicit desktop_app_tile(const std::u32string &name);
        virtual void set_icon_source(std::shared_ptr<const drawing_image> value);
        virtual void set_icon_color(uint32_t value);
};