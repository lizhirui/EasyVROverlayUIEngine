#pragma once

#include <easyvrui/control/button.h>
#include <cstdint>
#include <string>

enum class screen_toolbar_icon_t
{
    pin,
    power
};

class screen_toolbar_icon_button : public easyvrui::button
{
    private:
        static constexpr uint32_t IDLE_BACKGROUND_COLOR = 0x1e293bffu;
        static constexpr uint32_t PIN_HOVER_BACKGROUND_COLOR = 0x2a3b53ffu;
        static constexpr uint32_t PIN_ACTIVE_BACKGROUND_COLOR = 0x1e3a5fffu;
        static constexpr uint32_t PIN_ACTIVE_OUTLINE_COLOR = 0x4da3ffffu;
        static constexpr uint32_t PIN_ACTIVE_ICON_COLOR = 0x60b2ffffu;
        static constexpr uint32_t POWER_HOVER_BACKGROUND_COLOR = 0xc94444ffu;
        static constexpr uint32_t IDLE_ICON_COLOR = 0xe2e8f0ffu;
        static constexpr uint32_t POWER_HOVER_ICON_COLOR = 0xffffffffu;
        static constexpr double ICON_STROKE = 2.0;
        screen_toolbar_icon_t symbol;
        std::u32string hint_text;
        double density_scale = 1.0;
        bool pinned = false;

        void render_pin(easyvrui::render_context &context, double center_x, double center_y, uint32_t color) const;
        void render_power(easyvrui::render_context &context, double center_x, double center_y, uint32_t color) const;

    protected:
        void render(easyvrui::render_context &context) const override;
        void render_overlay(easyvrui::render_context &context) const override;

    public:
        screen_toolbar_icon_button(const std::u32string &name, screen_toolbar_icon_t icon);
        void set_pinned(bool value);
        void set_density_scale(double value);
        const std::u32string &get_hint_text() const;
        void set_hint_text(const std::u32string &value);
};