#pragma once

#include "easyvr/render/render_context.h"
#include "easyvr/common/value.h"
#include <cstddef>
#include <cstdint>
#include <string>

class designer_render_context : public easyvr::render_context
{
    private:
        static constexpr uint32_t SCREEN_BACKGROUND = 0x243348ffu;
        static constexpr uint32_t SCREEN_FOREGROUND = 0xdce7f5ffu;
        easyvr::render_context &target;
        double left;
        double top;
        double zoom;
        std::u32string screen_text;
        size_t clip_depth = 0u;

        easyvr::render_rectangle_t transform_rectangle(easyvr::render_rectangle_t rectangle) const;
        drawing_path transform_path(const drawing_path &path) const;
        void render_container(const easyvr::control &item);

    public:
        designer_render_context(easyvr::render_context &target, double left, double top, double zoom, std::u32string screen_text);
        ~designer_render_context() override;
        easyvr::render_rectangle_t get_rectangle(const easyvr::control &item) const override;
        easyvr::render_rectangle_t get_popup_rectangle(const easyvr::item_control &item) const override;
        bool is_hovered(const easyvr::control &item) const override;
        bool is_hovered(const easyvr::control &item, const easyvr::render_rectangle_t &rectangle) const override;
        bool is_focused(const easyvr::control &item) const override;
        bool is_blinking() const override;
        bool is_active(const easyvr::window &item) const override;
        bool is_blocked(const easyvr::window &item) const override;
        bool is_close_button_hovered(const easyvr::window &item) const override;
        int64_t get_hovered_item(const easyvr::item_control &item) const override;
        double measure(const std::u32string &text, const easyvr::font_t &font) override;
        void fill(const easyvr::render_rectangle_t &rectangle, uint32_t color) override;
        void outline(const easyvr::render_rectangle_t &rectangle, uint32_t color, double thickness) override;
        void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness) override;
        void draw_text(const std::u32string &value, const easyvr::font_t &font, const easyvr::render_rectangle_t &rectangle, uint32_t color, bool center) override;
        void push_clip(const easyvr::render_rectangle_t &rectangle) override;
        void pop_clip() override;
        void render_child_list(const easyvr::window &item) override;
        void render_overlay_list(const easyvr::window &item) override;
        void fill_ellipse(double x, double y, double radius_x, double radius_y, uint32_t color) override;
        void outline_ellipse(double x, double y, double radius_x, double radius_y, uint32_t color, double thickness) override;
        void fill_rounded_rectangle(const easyvr::render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color) override;
        void outline_rounded_rectangle(const easyvr::render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness) override;
        void draw_image(const drawing_image &image, const easyvr::render_rectangle_t &rectangle, double opacity) override;
        void draw_screen(uint64_t screen_id, const easyvr::render_rectangle_t &rectangle) override;
        void fill_path(const drawing_path &path, uint32_t color) override;
        void outline_path(const drawing_path &path, uint32_t color, double thickness) override;
        void render_window(const easyvr::window &item);
};