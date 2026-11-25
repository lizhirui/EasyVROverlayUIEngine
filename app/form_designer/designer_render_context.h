#pragma once

#include <easyvrui.h>
#include <cstddef>
#include <cstdint>
#include <string>

class designer_render_context : public easyvrui::render_context
{
    private:
        class scroll_access;
        class menu_access;
        class window_access;
        class pointer_access;
        static constexpr uint32_t SCREEN_BACKGROUND = 0x243348ffu;
        static constexpr uint32_t SCREEN_FOREGROUND = 0xdce7f5ffu;
        easyvrui::render_context &target;
        double left;
        double top;
        double zoom;
        std::u32string screen_text;
        size_t clip_depth = 0u;

        easyvrui::render_rectangle_t transform_rectangle(easyvrui::render_rectangle_t rectangle) const;
        drawing_path transform_path(const drawing_path &path) const;
        void render_container(const easyvrui::control &item);

    public:
        designer_render_context(easyvrui::render_context &target, double left, double top, double zoom, std::u32string screen_text);
        ~designer_render_context() override;
        static easyvrui::render_rectangle_t get_unclipped_rectangle(const easyvrui::control &item);
        static easyvrui::rectangle_t get_clipped_rectangle(const easyvrui::control &item);
        static easyvrui::render_rectangle_t get_viewport_rectangle(const easyvrui::scrollpanel &item, const easyvrui::render_rectangle_t &rectangle);
        static void restore_scroll_position(easyvrui::scrollpanel &item, const easyvrui::scrollpanel &previous);
        static easyvrui::render_rectangle_t get_menu_item_rectangle(const easyvrui::menubar &menu, const easyvrui::menuitem &item);
        static easyvrui::render_rectangle_t get_menu_area_rectangle(const easyvrui::window &item);
        static easyvrui::render_rectangle_t get_client_rectangle(const easyvrui::window &item);
        static void cancel_pointer_capture(easyvrui::control &item, const std::u32string &hand);
        easyvrui::render_rectangle_t get_rectangle(const easyvrui::control &item) const override;
        easyvrui::render_rectangle_t get_popup_rectangle(const easyvrui::item_control &item) const override;
        bool is_hovered(const easyvrui::control &item) const override;
        bool is_hovered(const easyvrui::control &item, const easyvrui::render_rectangle_t &rectangle) const override;
        bool is_focused(const easyvrui::control &item) const override;
        bool is_blinking() const override;
        bool is_active(const easyvrui::window &item) const override;
        bool is_blocked(const easyvrui::window &item) const override;
        bool is_close_button_hovered(const easyvrui::window &item) const override;
        int64_t get_hovered_item(const easyvrui::item_control &item) const override;
        double measure(const std::u32string &text, const easyvrui::font_t &font) override;
        void fill(const easyvrui::render_rectangle_t &rectangle, uint32_t color) override;
        void outline(const easyvrui::render_rectangle_t &rectangle, uint32_t color, double thickness) override;
        void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness) override;
        void draw_text(const std::u32string &value, const easyvrui::font_t &font, const easyvrui::render_rectangle_t &rectangle, uint32_t color, bool center) override;
        void draw_rich_text(const std::vector<easyvrui::rich_text_t> &value, const easyvrui::font_t &font, const easyvrui::render_rectangle_t &rectangle, uint32_t color, bool multiline, easyvrui::horizontal_alignment_t horizontal, easyvrui::vertical_alignment_t vertical) override;
        void push_clip(const easyvrui::render_rectangle_t &rectangle) override;
        void pop_clip() override;
        void render_control_list(const easyvrui::window &item) override;
        void render_overlay_list(const easyvrui::window &item) override;
        void fill_ellipse(double x, double y, double radius_x, double radius_y, uint32_t color) override;
        void outline_ellipse(double x, double y, double radius_x, double radius_y, uint32_t color, double thickness) override;
        void fill_rounded_rectangle(const easyvrui::render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color) override;
        void outline_rounded_rectangle(const easyvrui::render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness) override;
        void draw_image(const drawing_image &image, const easyvrui::render_rectangle_t &rectangle, double opacity) override;
        void draw_screen(uint64_t screen_id, const easyvrui::render_rectangle_t &rectangle) override;
        void fill_path(const drawing_path &path, uint32_t color) override;
        void outline_path(const drawing_path &path, uint32_t color, double thickness) override;
        void render_window(const easyvrui::window &item);
};