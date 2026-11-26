#include "command_renderer.h"
#include "hover_tip.h"
#include "render_style.h"
#include "easyvrui/common/require.h"
#include "drawing_image.h"
#include "drawing_path.h"
#include "common/text_encoding.h"
#include "common/drawing_validation.h"
#include "common/error.h"
#include "core/ui_runtime.h"
#include "control/window.h"
#include "control/menu_container.h"
#include "control/scrollpanel.h"
#include "control/item_control.h"
#include <algorithm>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <limits>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    command_renderer::command_renderer(ui_runtime &runtime, const window &surface, bool blink) : runtime(runtime), surface(surface), blink(blink)
    {
    }

    uint64_t command_renderer::get_node_id(uint64_t object_id, uint64_t segment)
    {
        REQUIRE((object_id > 0u) && (segment < NODE_SEGMENT_COUNT), error_key_t::window_render_failed);
        REQUIRE(object_id <= ((numeric_limits<uint64_t>::max() - segment) / NODE_SEGMENT_COUNT), error_key_t::window_render_failed);
        return (object_id * NODE_SEGMENT_COUNT) + segment;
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
        REQUIRE(!rendering, error_key_t::window_render_failed);
        rendering = true;
        rectangle_cache.clear();

        try
        {
            node_list.clear();
            begin_node(get_node_id(runtime.get_id(surface), 0u));
            uint32_t background = surface.get_background_color();

            if((background & render_style::COLOR_ALPHA_MASK) != 0u)
            {
                auto extent = surface.get_surface_rectangle();
                buffer.fill(0.0, 0.0, static_cast<double>(extent.width), static_cast<double>(extent.height), background);
            }

            surface.render(*this);
            finish_node();
            clip_list.clear();
            rendering = false;
            return move(node_list);
        }
        catch(...)
        {
            rendering = false;
            rendering_child = false;
            node = 0u;
            node_list.clear();
            clip_list.clear();
            clip_floor = 0u;
            buffer.clear();
            throw;
        }
    }

    render_rectangle_t command_renderer::get_rectangle(const control &item) const
    {
        if(!rendering)
        {
            return calculate_rectangle(item);
        }

        auto revision = runtime.get_revision(surface);

        if(rectangle_revision != revision)
        {
            rectangle_cache.clear();
            rectangle_revision = revision;
        }

        auto id = runtime.get_id(item);

        if(auto found = rectangle_cache.find(id); found != rectangle_cache.end())
        {
            return found->second;
        }

        auto rectangle = calculate_rectangle(item);
        rectangle_cache.emplace(id, rectangle);
        return rectangle;
    }

    render_rectangle_t command_renderer::calculate_rectangle(const control &item) const
    {
        auto ancestor = dynamic_cast<const control *>(item.get_parent());

        while(ancestor != nullptr)
        {
            if(dynamic_cast<const scrollpanel *>(ancestor) != nullptr)
            {
                return scrollpanel::get_unclipped_rectangle(item);
            }

            ancestor = dynamic_cast<const control *>(ancestor->get_parent());
        }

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
        bool is_window = dynamic_cast<const window *>(&item) != nullptr;

        return ranges::any_of(runtime.pointer_map, [id, is_window](const auto &entry)
        {
            const auto &hover = entry.second.hover;
            return (hover && !hover->blocked) && ((hover->control == id) || ((is_window && (hover->window == id)) && (hover->target == interaction_target_t::surface)));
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

            bool horizontal = (hover->left >= rectangle.left) && (hover->left < (rectangle.left + rectangle.width));
            bool vertical = (hover->top >= rectangle.top) && (hover->top < (rectangle.top + rectangle.height));
            return horizontal && vertical;
        });
    }

    bool command_renderer::is_focused(const control &item) const
    {
        return runtime.is_focused(item);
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
            return ((entry.second.hover && !entry.second.hover->blocked) && (entry.second.hover->window == id)) && (entry.second.hover->target == interaction_target_t::close_button);
        });
    }

    int64_t command_renderer::get_hovered_item(const item_control &item) const
    {
        for(const auto &[hand, pointer] : runtime.pointer_map)
        {
            if((pointer.hover && !pointer.hover->blocked) && (pointer.hover->control == runtime.get_id(item)))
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
        buffer.draw_text(convert_u32str_to_str(value), convert_u32str_to_str(face.family), face.size, face.bold, face.italic, rectangle.left, rectangle.top, rectangle.width, rectangle.height, color, center, face.underline, face.strikethrough);
    }

    void command_renderer::draw_rich_text(const vector<rich_text_t> &value, const font_t &font, const render_rectangle_t &rectangle, uint32_t color, bool multiline, horizontal_alignment_t horizontal, vertical_alignment_t vertical)
    {
        buffer.draw_rich_text(value, font, rectangle, color, multiline, horizontal, vertical);
    }

    void command_renderer::push_clip(const render_rectangle_t &rectangle)
    {
        validate_drawing_rectangle(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
        clip_list.push_back(rectangle);

        try
        {
            buffer.push_clip(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
        }
        catch(...)
        {
            clip_list.pop_back();
            throw;
        }
    }

    void command_renderer::pop_clip()
    {
        REQUIRE(clip_list.size() > clip_floor, error_key_t::window_render_failed);
        buffer.pop_clip();
        clip_list.pop_back();
    }

    void command_renderer::render_control_list(const window &item)
    {
        REQUIRE((rendering && !rendering_child) && (&item == &surface), error_key_t::window_render_failed);
        finish_node();
        size_t inherited_clip_count = clip_list.size();
        vector<uint64_t> child_id_list;

        for(auto child : runtime.get_descendant_list(item))
        {
            child_id_list.push_back(runtime.get_id(*child));
        }

        for(uint64_t child_id : child_id_list)
        {
            auto child = runtime.get_widget(child_id);

            if((!child || dynamic_pointer_cast<menu_container>(child)) || (runtime.get_owning_window(*child).get() != &item))
            {
                continue;
            }

            begin_node(get_node_id(runtime.get_id(*child), 0u));
            auto ancestor = dynamic_cast<control *>(child->get_parent());

            while((ancestor != nullptr) && (ancestor != &item))
            {
                auto rectangle = get_rectangle(*ancestor);

                if(auto panel = dynamic_cast<scrollpanel *>(ancestor))
                {
                    rectangle = panel->get_viewport_rectangle(rectangle);
                }

                push_clip(rectangle);
                ancestor = dynamic_cast<control *>(ancestor->get_parent());
            }

            clip_floor = clip_list.size();
            rendering_child = true;

            try
            {
                child->render(*this);
            }
            catch(...)
            {
                rendering_child = false;
                clip_floor = 0u;
                throw;
            }

            rendering_child = false;
            clip_floor = 0u;

            while(clip_list.size() > inherited_clip_count)
            {
                pop_clip();
            }

            finish_node();
        }

        begin_node(get_node_id(runtime.get_id(item), MIDDLE_SEGMENT));
    }

    void command_renderer::render_overlay_list(const window &item)
    {
        REQUIRE((rendering && !rendering_child) && (&item == &surface), error_key_t::window_render_failed);
        finish_node();
        size_t inherited_clip_count = clip_list.size();
        vector<uint64_t> child_id_list;

        for(auto child : runtime.get_descendant_list(item))
        {
            child_id_list.push_back(runtime.get_id(*child));
        }

        for(uint64_t child_id : child_id_list)
        {
            auto child = runtime.get_widget(child_id);

            if((!child || dynamic_pointer_cast<menu_container>(child)) || (runtime.get_owning_window(*child).get() != &item))
            {
                continue;
            }

            begin_node(get_node_id(runtime.get_id(*child), OVERLAY_SEGMENT));
            clip_floor = inherited_clip_count;
            rendering_child = true;

            try
            {
                child->render_overlay(*this);
            }
            catch(...)
            {
                rendering_child = false;
                clip_floor = 0u;
                throw;
            }

            rendering_child = false;
            clip_floor = 0u;

            while(clip_list.size() > inherited_clip_count)
            {
                pop_clip();
            }

            finish_node();
        }

        begin_node(get_node_id(runtime.get_id(item), TRAILING_SEGMENT));

        for(uint64_t child_id : child_id_list)
        {
            auto child = runtime.get_widget(child_id);

            if(child && (runtime.get_owning_window(*child).get() == &item))
            {
                hover_tip::render_tip(*this, *child, child->get_tooltip_text());
            }
        }

        hover_tip::render_tip(*this, item, item.get_tooltip_text());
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

    void command_renderer::draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle)
    {
        buffer.draw_screen(rectangle.left, rectangle.top, rectangle.width, rectangle.height, screen_id);
    }

    void command_renderer::draw_screen(uint64_t screen_id, const render_rectangle_t &rectangle, bool accept_pointer)
    {
        buffer.draw_screen(rectangle.left, rectangle.top, rectangle.width, rectangle.height, screen_id, accept_pointer);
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