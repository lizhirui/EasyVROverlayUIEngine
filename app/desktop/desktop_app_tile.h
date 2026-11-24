#pragma once

#include <easyvrui.h>
#include <cstdint>
#include <memory>
#include <string>

class drawing_image;

class desktop_app_tile : public easyvrui::button
{
    private:
        static constexpr double CORNER_RADIUS = 14.0;
        static constexpr double ICON_EDGE = 64.0;
        static constexpr double ICON_TOP_PADDING = 8.0;
        static constexpr double CAPTION_TOP = 78.0;
        static constexpr double CAPTION_HEIGHT = 56.0;
        static constexpr double CAPTION_HORIZONTAL_PADDING = 8.0;
        static constexpr uint32_t FALLBACK_TEXT_COLOR = 0xffffffffu;
        static constexpr uint32_t REMOVE_BADGE_COLOR = 0xba2637ffu;
        static constexpr double REMOVE_BADGE_RADIUS = 13.0;
        static constexpr double REMOVE_BADGE_INSET = 20.0;
        static constexpr double REMOVE_MARK_EXTENT = 4.5;
        static constexpr double REMOVE_MARK_THICKNESS = 2.5;
        std::shared_ptr<const drawing_image> icon_source;
        uint32_t icon_color = 0x346eaaffu;
        easyvrui::font_t icon_font{U"Segoe UI", 30u, true, false};
        bool user_application;
        bool removal_mode = false;
        bool administrator_badge = false;

    protected:
        void render(easyvrui::render_context &context) const override;

    public:
        explicit desktop_app_tile(const std::u32string &name, bool removable = false);
        virtual void set_icon_source(std::shared_ptr<const drawing_image> value);
        virtual void set_icon_color(uint32_t value);
        virtual void set_removal_mode(bool value);
        void set_administrator_badge(bool value);
};