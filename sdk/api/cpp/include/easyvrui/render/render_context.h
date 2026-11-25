#pragma once

#include "engine_interface_api.h"
#include "render_style.h"
#include <cstdint>
#include <string>
#include <vector>

class drawing_image;
class drawing_path;

namespace easyvrui
{
    using std::u32string;
    class control;
    class item_control;
    class text_control;
    class window;
    struct font_t;
    struct rich_text_t;
    enum class horizontal_alignment_t;
    enum class vertical_alignment_t;

    struct render_rectangle_t
    {
        double left = 0.0;
        double top = 0.0;
        double width = 0.0;
        double height = 0.0;
    };

    class render_context
    {
        public:
            virtual ~render_context() = default;
            virtual render_rectangle_t get_rectangle(const control &item) const = 0;
            virtual render_rectangle_t get_popup_rectangle(const item_control &item) const = 0;
            virtual bool is_hovered(const control &item) const = 0;
            virtual bool is_hovered(const control &item, const render_rectangle_t &rectangle) const = 0;
            virtual bool is_focused(const control &item) const = 0;
            virtual bool is_blinking() const = 0;
            virtual bool is_active(const window &item) const = 0;
            virtual bool is_blocked(const window &item) const = 0;
            virtual bool is_close_button_hovered(const window &item) const = 0;
            virtual int64_t get_hovered_item(const item_control &item) const = 0;
            virtual double measure(const u32string &text, const font_t &font) = 0;
            virtual void fill(const render_rectangle_t &rectangle, uint32_t color) = 0;
            virtual void outline(const render_rectangle_t &rectangle, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0;
            virtual void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness = render_style::FOCUSED_OUTLINE_THICKNESS) = 0;
            virtual void draw_text(const u32string &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool center = false) = 0;

            ENGINE_INTERFACE_API virtual void draw_rich_text(const std::vector<rich_text_t> &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool multiline, horizontal_alignment_t horizontal, vertical_alignment_t vertical);
            virtual void push_clip(const render_rectangle_t &rectangle) = 0;
            virtual void pop_clip() = 0;
            virtual void render_control_list(const window &item) = 0;
            virtual void render_overlay_list(const window &item) = 0;
            virtual void fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color) = 0;
            virtual void outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0;
            virtual void fill_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color) = 0;
            virtual void outline_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0;
            virtual void draw_image(const drawing_image &image, const render_rectangle_t &rectangle, double opacity = 1.0) = 0;
            virtual void draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle) = 0;

            ENGINE_INTERFACE_API virtual void draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle, bool accept_pointer);
            virtual void fill_path(const drawing_path &path, uint32_t color) = 0;
            virtual void outline_path(const drawing_path &path, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) = 0;

            ENGINE_INTERFACE_API virtual void render_control(const control &item);
            ENGINE_INTERFACE_API virtual void render_control_overlay(const control &item);
            ENGINE_INTERFACE_API void fill_circle(double center_x, double center_y, double radius, uint32_t color);
            ENGINE_INTERFACE_API void draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS);
            ENGINE_INTERFACE_API static render_rectangle_t get_inset_rectangle(render_rectangle_t rectangle, double left_padding, double right_padding, double top_padding = 0.0, double bottom_padding = 0.0);
            ENGINE_INTERFACE_API render_rectangle_t get_inset_rectangle(const control &item, double left_padding, double right_padding) const;
            ENGINE_INTERFACE_API void draw_control(const control &item, bool highlight = true);
            ENGINE_INTERFACE_API uint32_t get_foreground(const text_control &item) const;
    };
}