#pragma once

#include "engine_interface_api.h"
#include "easyvrui/serialization/wire_value.h"
#include "common/value.h"
#include "render_context.h"
#include "drawing_buffer.h"
#include <cstddef>
#include <cstdint>
#include <vector>
#include <unordered_map>

namespace easyvrui
{
    class ui_runtime;

    struct render_node_t
    {
        uint64_t id = 0u;
        json command_list = json::array();
    };

    class command_renderer : public render_context
    {
        private:
            static constexpr uint64_t NODE_SEGMENT_COUNT = 4u;
            static constexpr uint64_t OVERLAY_SEGMENT = 1u;
            static constexpr uint64_t MIDDLE_SEGMENT = 2u;
            static constexpr uint64_t TRAILING_SEGMENT = 3u;
            ui_runtime &runtime;
            const window &surface;
            bool blink;
            bool rendering = false;
            bool rendering_child = false;
            ::drawing_buffer buffer;
            uint64_t node = 0u;
            std::vector<render_node_t> node_list;
            std::vector<render_rectangle_t> clip_list;
            std::size_t clip_floor = 0u;
            mutable std::unordered_map<uint64_t, render_rectangle_t> rectangle_cache;
            mutable uint64_t rectangle_revision = 0u;

            static uint64_t get_node_id(uint64_t object_id, uint64_t segment);
            void begin_node(uint64_t id);
            void finish_node();
            render_rectangle_t calculate_rectangle(const control &item) const;

        public:
            ENGINE_INTERFACE_API command_renderer(ui_runtime &runtime, const window &surface, bool blink);
            ENGINE_INTERFACE_API std::vector<render_node_t> get_node_list();
            ENGINE_INTERFACE_API render_rectangle_t get_rectangle(const control &item) const override;
            ENGINE_INTERFACE_API render_rectangle_t get_popup_rectangle(const item_control &item) const override;
            ENGINE_INTERFACE_API bool is_hovered(const control &item) const override;
            ENGINE_INTERFACE_API bool is_hovered(const control &item, const render_rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API bool is_focused(const control &item) const override;
            ENGINE_INTERFACE_API bool is_blinking() const override;
            ENGINE_INTERFACE_API bool is_active(const window &item) const override;
            ENGINE_INTERFACE_API bool is_blocked(const window &item) const override;
            ENGINE_INTERFACE_API bool is_close_button_hovered(const window &item) const override;
            ENGINE_INTERFACE_API int64_t get_hovered_item(const item_control &item) const override;
            ENGINE_INTERFACE_API double measure(const std::u32string &value, const font_t &face) override;
            ENGINE_INTERFACE_API void fill(const render_rectangle_t &rectangle, uint32_t color) override;
            ENGINE_INTERFACE_API void outline(const render_rectangle_t &rectangle, uint32_t color, double thickness) override;
            ENGINE_INTERFACE_API void draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness) override;
            ENGINE_INTERFACE_API void draw_text(const std::u32string &value, const font_t &face, const render_rectangle_t &rectangle, uint32_t color, bool center) override;
            void draw_rich_text(const std::vector<rich_text_t> &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool multiline, horizontal_alignment_t horizontal, vertical_alignment_t vertical) override;
            ENGINE_INTERFACE_API void push_clip(const render_rectangle_t &rectangle) override;
            ENGINE_INTERFACE_API void pop_clip() override;
            ENGINE_INTERFACE_API void render_control_list(const window &item) override;
            ENGINE_INTERFACE_API void render_overlay_list(const window &item) override;
            ENGINE_INTERFACE_API void fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color) override;
            ENGINE_INTERFACE_API void outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) override;
            ENGINE_INTERFACE_API void fill_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color) override;
            ENGINE_INTERFACE_API void outline_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) override;
            ENGINE_INTERFACE_API void draw_image(const drawing_image &image, const render_rectangle_t &rectangle, double opacity = 1.0) override;
            ENGINE_INTERFACE_API void draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle) override;
            ENGINE_INTERFACE_API void draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle, bool accept_pointer) override;
            ENGINE_INTERFACE_API void fill_path(const drawing_path &path, uint32_t color) override;
            ENGINE_INTERFACE_API void outline_path(const drawing_path &path, uint32_t color, double thickness = render_style::NORMAL_OUTLINE_THICKNESS) override;
    };
}