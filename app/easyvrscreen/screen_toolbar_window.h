#pragma once

#include "screen_toolbar_icon_button.h"
#include "screen_toolbar_ui.h"
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

class screen_window;
struct screen_input_setting_t;

class screen_toolbar_window : public screen_toolbar_ui
{
    private:
        class hover_target;

        struct control_geometry_t
        {
            easyvrui::text_control *item;
            easyvrui::rectangle_t rectangle;
            easyvrui::font_t font;
        };

        static constexpr std::chrono::milliseconds HIDE_DELAY{300};
        static constexpr uint32_t TOOLBAR_BACKGROUND_COLOR = 0x202834e8u;
        static constexpr uint64_t BASE_EDGE_PADDING = 8u;
        static constexpr uint64_t BASE_CONTROL_GAP = 6u;
        static constexpr uint64_t MAXIMUM_TEXTURE_WIDTH = 3840u;
        std::shared_ptr<screen_toolbar_icon_button> pin_button;
        std::shared_ptr<screen_toolbar_icon_button> power_button;
        std::shared_ptr<hover_target> virtual_keyboard_hover;
        std::shared_ptr<hover_target> ime_hover;
        easyvrui::rectangle_t base_panel_rectangle;
        easyvrui::rectangle_t base_window_rectangle;
        std::vector<control_geometry_t> geometry_list;
        double density_scale = 1.0;
        std::weak_ptr<screen_window> target;
        std::set<std::u32string> hover_hand_set;
        std::optional<std::chrono::steady_clock::time_point> hide_after;
        std::u32string capture_caption;
        std::u32string render_caption;
        std::u32string pin_caption;
        std::u32string unpin_caption;
        bool pinned = false;

        static std::u32string format_number(uint64_t value);
        static std::u32string format_rate(double value);
        void replace_panel();
        void replace_control(easyvrui::control &entry, const std::shared_ptr<easyvrui::control> &item);
        void replace_checkbox(std::shared_ptr<easyvrui::checkbox> &entry);
        std::shared_ptr<screen_toolbar_icon_button> replace_icon_button(std::shared_ptr<easyvrui::button> &entry, screen_toolbar_icon_t symbol);
        double get_caption_width(const control_geometry_t &entry, const easyvrui::font_t &face) const;
        static double get_text_chrome(const control_geometry_t &entry);
        double get_density_limit() const;
        uint64_t scale_pixel(uint64_t value) const;
        void apply_layout();
        void set_panel_visible(bool value);
        void bind_hover(easyvrui::control &item);
        void notify_input_changed();
        void refresh_keyboard_input();

    public:
        std::function<void(const screen_input_setting_t &)> save_input;
        std::function<void(screen_window &)> reset_target;
        std::function<void()> request_exit;
        std::function<void(bool)> save_pin;

        screen_toolbar_window(const std::u32string &name, const screen_input_setting_t &input_setting);
        void set_rate_caption(const std::u32string &capture, const std::u32string &render);
        void set_pin_caption(const std::u32string &pin, const std::u32string &unpin);
        void set_exit_caption(const std::u32string &caption);
        void set_pinned(bool value);
        void set_target(const std::shared_ptr<screen_window> &item);
        double get_density_scale() const;
        void update_density(double physical_width, uint64_t surface_width);
        void refresh_layout();
        void refresh_target();
        void refresh_rate();
        void update_hover(std::chrono::steady_clock::time_point now);
};