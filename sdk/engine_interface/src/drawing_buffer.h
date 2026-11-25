#pragma once

#include "engine_interface_api.h"
#include "easyvrui/common/value.h"
#include "easyvrui/render/render_style.h"
#include <json.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

class drawing_path;

namespace easyvrui
{
    struct render_rectangle_t;
}

class drawing_buffer
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

        static nlohmann::json encode_rectangle(double left, double top, double width, double height);
        static nlohmann::json encode_ellipse(double center_x, double center_y, double radius_x, double radius_y);
        static nlohmann::json encode_path(const drawing_path &path);

    public:
        ENGINE_INTERFACE_API drawing_buffer();
        ENGINE_INTERFACE_API ~drawing_buffer();
        drawing_buffer(const drawing_buffer &) = delete;
        drawing_buffer &operator=(const drawing_buffer &) = delete;
        ENGINE_INTERFACE_API drawing_buffer(drawing_buffer &&other) noexcept;
        ENGINE_INTERFACE_API drawing_buffer &operator=(drawing_buffer &&other) noexcept;
        ENGINE_INTERFACE_API void clear();
        ENGINE_INTERFACE_API const nlohmann::json &get_command_list() const;
        ENGINE_INTERFACE_API void fill(double left, double top, double width, double height, uint32_t color);
        ENGINE_INTERFACE_API void outline(double left, double top, double width, double height, uint32_t color, double thickness);
        ENGINE_INTERFACE_API void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness);
        ENGINE_INTERFACE_API void draw_text(std::string_view text, std::string_view family, uint64_t size, bool bold, bool italic, double left, double top, double width, double height, uint32_t color, bool center, bool underline = false, bool strikethrough = false);
        void draw_rich_text(const std::vector<easyvrui::rich_text_t> &value, const easyvrui::font_t &font, const easyvrui::render_rectangle_t &rectangle, uint32_t color, bool multiline, easyvrui::horizontal_alignment_t horizontal, easyvrui::vertical_alignment_t vertical);
        ENGINE_INTERFACE_API void push_clip(double left, double top, double width, double height);
        ENGINE_INTERFACE_API void pop_clip();
        ENGINE_INTERFACE_API void fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color);
        ENGINE_INTERFACE_API void outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS);
        ENGINE_INTERFACE_API void fill_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color);
        ENGINE_INTERFACE_API void outline_rounded_rectangle(double left, double top, double width, double height, double radius_x, double radius_y, uint32_t color, double thickness = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS);
        ENGINE_INTERFACE_API void draw_image(double left, double top, double width, double height, uint64_t image_width, uint64_t image_height, std::span<const uint8_t> pixel_data, double opacity = 1.0);
        ENGINE_INTERFACE_API void draw_screen(double left, double top, double width, double height, uint64_t screen_id, bool accept_pointer = false);
        ENGINE_INTERFACE_API void fill_path(const drawing_path &path, uint32_t color);
        ENGINE_INTERFACE_API void outline_path(const drawing_path &path, uint32_t color, double thickness = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS);
        ENGINE_INTERFACE_API void fill_circle(double center_x, double center_y, double radius, uint32_t color);
        ENGINE_INTERFACE_API void draw_circle(double center_x, double center_y, double radius, uint32_t color, double thickness = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS);
};