#include "command_renderer.h"
#include "drawing_image.h"
#include "drawing_path.h"
#include "common/text_encoding.h"
#include "core/ui_runtime.h"
#include "control/window.h"
#include "control/item_control.h"
#include <algorithm>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace easyvr
{
    using namespace std;

    command_renderer::command_renderer(ui_runtime &runtime, const window &surface, bool blink) : runtime(runtime), surface(surface), blink(blink)
    {
    }

    void command_renderer::begin_node(uint64_t id)
    {
        node = id;
        buffer.clear();

        for(const auto &rectangle : clip_list)
        {
            buffer.push_clip(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
        }
    }

    void command_renderer::finish_node()
    {
        if(node == 0u)
        {
            return;
        }

        for(size_t index = 0u;index < clip_list.size();index++)
        {
            buffer.pop_clip();
        }

        node_list.push_back(render_node_t{node, buffer.get_command_list()});
        node = 0u;
    }

    vector<render_node_t> command_renderer::get_node_list()
    {
        begin_node(runtime.get_id(surface) * NODE_SEGMENT_COUNT);
        buffer.fill(0.0, 0.0, static_cast<double>(surface.get_rect().width), static_cast<double>(surface.get_rect().height), surface.get_background_color());
        surface.render(*this);
        finish_node();
        return move(node_list);
    }

    render_rectangle_t command_renderer::get_rectangle(const control &item) const
    {
        auto rectangle = runtime.get_absolute_rect(item);
        return {static_cast<double>(rectangle.left), static_cast<double>(rectangle.top), static_cast<double>(rectangle.width), static_cast<double>(rectangle.height)};
    }

    render_rectangle_t command_renderer::get_popup_rectangle(const item_control &item) const
    {
        auto rectangle = runtime.get_popup_rectangle(item);
        return {static_cast<double>(rectangle.left), static_cast<double>(rectangle.top), static_cast<double>(rectangle.width), static_cast<double>(rectangle.height)};
    }

    bool command_renderer::is_hovered(const control &item) const
    {
        uint64_t id = runtime.get_id(item);

        return ranges::any_of(runtime.pointer_map, [id](const auto &entry)
        {
            return entry.second.hover && entry.second.hover->control == id;
        });
    }

    bool command_renderer::is_hovered(const control &item, const render_rectangle_t &rectangle) const
    {
        uint64_t id = runtime.get_id(item);

        return ranges::any_of(runtime.pointer_map, [id, &rectangle](const auto &entry)
        {
            const auto &hover = entry.second.hover;

            if(!hover)
            {
                return false;
            }

            if(hover->control != id)
            {
                return false;
            }

            if(hover->blocked)
            {
                return false;
            }

            bool horizontal = (hover->left >= rectangle.left) && hover->left < rectangle.left + rectangle.width;
            bool vertical = (hover->top >= rectangle.top) && hover->top < rectangle.top + rectangle.height;
            return horizontal && vertical;
        });
    }

    bool command_renderer::is_focused(const control &item) const
    {
        return runtime.focus == runtime.get_id(item);
    }

    bool command_renderer::is_blinking() const
    {
        return blink;
    }

    bool command_renderer::is_active(const window &item) const
    {
        return runtime.active == runtime.get_id(item);
    }

    bool command_renderer::is_blocked(const window &item) const
    {
        return runtime.is_blocked(item);
    }

    bool command_renderer::is_close_button_hovered(const window &item) const
    {
        uint64_t id = runtime.get_id(item);

        return ranges::any_of(runtime.pointer_map, [id](const auto &entry)
        {
            return entry.second.hover && entry.second.hover->window == id && entry.second.hover->target == interaction_target_t::close_button;
        });
    }

    int64_t command_renderer::get_hovered_item(const item_control &item) const
    {
        for(const auto &[hand, pointer] : runtime.pointer_map)
        {
            if(pointer.hover && (pointer.hover->control == runtime.get_id(item)))
            {
                return runtime.get_item_at(item, pointer.hover->left, pointer.hover->top);
            }
        }

        return -1;
    }

    double command_renderer::measure(const u32string &value, const font_t &face)
    {
        return runtime.measure(value, face);
    }

    void command_renderer::fill(const render_rectangle_t &rectangle, uint32_t color)
    {
        buffer.fill(rectangle.left, rectangle.top, rectangle.width, rectangle.height, color);
    }

    void command_renderer::outline(const render_rectangle_t &rectangle, uint32_t color, double thickness)
    {
        buffer.outline(rectangle.left, rectangle.top, rectangle.width, rectangle.height, color, thickness);
    }

    void command_renderer::draw_line(double x1, double y1, double x2, double y2, uint32_t color, double thickness)
    {
        buffer.draw_line(x1, y1, x2, y2, color, thickness);
    }

    void command_renderer::draw_text(const u32string &value, const font_t &face, const render_rectangle_t &rectangle, uint32_t color, bool center)
    {
        buffer.draw_text(convert_u32str_to_str(value), convert_u32str_to_str(face.family), face.size, face.bold, face.italic, rectangle.left, rectangle.top, rectangle.width, rectangle.height, color, center);
    }

    void command_renderer::push_clip(const render_rectangle_t &rectangle)
    {
        clip_list.push_back(rectangle);
        buffer.push_clip(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    }

    void command_renderer::pop_clip()
    {
        REQUIRE(!clip_list.empty(), error_key_t::window_render_failed);
        clip_list.pop_back();
        buffer.pop_clip();
    }

    void command_renderer::render_child_list(const window &item)
    {
        finish_node();
        auto inherited = clip_list;

        for(auto child : runtime.get_descendant_list(item))
        {
            begin_node(runtime.get_id(*child) * NODE_SEGMENT_COUNT);
            auto ancestor = dynamic_cast<control *>(child->get_parent());

            while((ancestor != nullptr) && (ancestor != &item))
            {
                push_clip(get_rectangle(*ancestor));
                ancestor = dynamic_cast<control *>(ancestor->get_parent());
            }

            child->render(*this);

            while(clip_list.size() > inherited.size())
            {
                pop_clip();
            }

            finish_node();
        }

        begin_node((runtime.get_id(item) * NODE_SEGMENT_COUNT) + MIDDLE_SEGMENT);
    }

    void command_renderer::render_overlay_list(const window &item)
    {
        finish_node();

        for(auto child : runtime.get_descendant_list(item))
        {
            begin_node((runtime.get_id(*child) * NODE_SEGMENT_COUNT) + OVERLAY_SEGMENT);
            child->render_overlay(*this);
            finish_node();
        }

        begin_node((runtime.get_id(item) * NODE_SEGMENT_COUNT) + TRAILING_SEGMENT);
    }

    void command_renderer::fill_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color)
    {
        buffer.fill_ellipse(center_x, center_y, radius_x, radius_y, color);
    }

    void command_renderer::outline_ellipse(double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness)
    {
        buffer.outline_ellipse(center_x, center_y, radius_x, radius_y, color, thickness);
    }

    void command_renderer::fill_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color)
    {
        buffer.fill_rounded_rectangle(rectangle.left, rectangle.top, rectangle.width, rectangle.height, radius_x, radius_y, color);
    }

    void command_renderer::outline_rounded_rectangle(const render_rectangle_t &rectangle, double radius_x, double radius_y, uint32_t color, double thickness)
    {
        buffer.outline_rounded_rectangle(rectangle.left, rectangle.top, rectangle.width, rectangle.height, radius_x, radius_y, color, thickness);
    }

    void command_renderer::draw_image(const drawing_image &image, const render_rectangle_t &rectangle, double opacity)
    {
        buffer.draw_image(rectangle.left, rectangle.top, rectangle.width, rectangle.height, image.get_width(), image.get_height(), image.get_pixel_data(), opacity);
    }

    void command_renderer::fill_path(const drawing_path &path, uint32_t color)
    {
        buffer.fill_path(path, color);
    }

    void command_renderer::outline_path(const drawing_path &path, uint32_t color, double thickness)
    {
        buffer.outline_path(path, color, thickness);
    }
}