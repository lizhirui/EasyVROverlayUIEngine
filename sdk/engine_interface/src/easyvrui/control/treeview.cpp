#include "treeview.h"
#include "common/keyboard_key.h"
#include "easyvrui/common/require.h"
#include "core/ui_runtime.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include "scrollpanel.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    treeview::treeview(const u32string &name) : selection_control(name, U"treeview"), node_list(*this)
    {
        set_background_color(render_style::INPUT_BACKGROUND_COLOR);
    }

    void treeview::append_visible_node_list(const tree_node_collection &value, size_t depth)
    {
        for(size_t index = 0u;index < value.get_size();index++)
        {
            const auto &item = value[index];
            visible_node_list.emplace_back(item, depth);

            if(item->get_expanded())
            {
                append_visible_node_list(item->get_node_list(), depth + size_t{1u});
            }
        }
    }

    void treeview::rebuild_visible_node_list()
    {
        auto previous = move(visible_node_list);
        append_visible_node_list(node_list, 0u);
        set_scroll_offset(scroll_offset);
        hovered_index = -1;
        pressed_index = -1;
        last_click_node = nullptr;
        invalidate();
    }

    void treeview::refresh_layout()
    {
        selection_control::refresh_layout();
        set_scroll_offset(scroll_offset);
    }

    void treeview::notify_node_list_changed()
    {
        auto retained = get_retained_owner();
        bool cleared = selected_node && (selected_node->get_tree() != this);

        if(cleared)
        {
            selected_node = nullptr;
        }

        rebuild_visible_node_list();

        if(cleared)
        {
            emit_node_event(on_selection_changed, nullptr);
        }

        event_args_t changed;
        on_node_list_changed.call(*this, changed);
    }

    void treeview::notify_node_expanded(tree_node &item)
    {
        auto retained = get_retained_owner();
        auto retained_node = item.weak_from_this().lock();
        bool expanded = item.get_expanded();
        rebuild_visible_node_list();
        emit_node_event(expanded ? on_node_expanded : on_node_collapsed, &item);
    }

    uint64_t treeview::get_maximum_scroll_offset() const
    {
        uint64_t count = static_cast<uint64_t>(visible_node_list.size());
        uint64_t visible_count = max(uint64_t{1u}, static_cast<uint64_t>(scrollpanel::get_unclipped_rectangle(*this).height) / ROW_HEIGHT);
        return count - min(count, visible_count);
    }

    double treeview::get_scrollbar_thumb_height() const
    {
        double height = scrollpanel::get_unclipped_rectangle(*this).height;

        if((height <= 0.0) || (get_maximum_scroll_offset() == 0u))
        {
            return height;
        }

        double ratio = min(1.0, height / (static_cast<double>(visible_node_list.size()) * static_cast<double>(ROW_HEIGHT)));
        return min(height, max(render_style::SCROLLBAR_MINIMUM_THUMB_SIZE, height * ratio));
    }

    int64_t treeview::get_row_at(double left, double top) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double width = rectangle.width;
        double height = rectangle.height;
        double content_width = max(0.0, width - (get_vertical_scrollbar_visible() ? render_style::SCROLLBAR_WIDTH : 0.0));

        if((!isfinite(left) || !isfinite(top)) || (((left < 0.0) || (left >= content_width)) || ((top < 0.0) || (top >= height))))
        {
            return -1;
        }

        auto index = static_cast<size_t>(top / static_cast<double>(ROW_HEIGHT)) + static_cast<size_t>(min(scroll_offset, get_maximum_scroll_offset()));
        return (index < visible_node_list.size()) ? static_cast<int64_t>(index) : -1;
    }

    void treeview::emit_node_event(event_container<tree_node_event_args_t> &handler, tree_node *node)
    {
        auto retained_node = node ? node->weak_from_this().lock() : shared_ptr<tree_node>{};
        tree_node_event_args_t event{{}, node};
        handler.call(*this, event);
    }

    bool treeview::is_focusable() const
    {
        return true;
    }

    bool treeview::is_blank_at(double local_left, double local_top) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double content_width = max(0.0, rectangle.width - (get_vertical_scrollbar_visible() ? render_style::SCROLLBAR_WIDTH : 0.0));

        if((!isfinite(local_left) || !isfinite(local_top)) || (((local_left < 0.0) || (local_left >= content_width)) || ((local_top < 0.0) || (local_top >= rectangle.height))))
        {
            return false;
        }

        return get_row_at(local_left, local_top) < 0;
    }

    void treeview::clear_selection()
    {
        last_click_node = nullptr;
        set_selected_node(nullptr);
    }

    tree_node_collection &treeview::get_node_list()
    {
        return node_list;
    }

    const tree_node_collection &treeview::get_node_list() const
    {
        return node_list;
    }

    tree_node *treeview::get_selected_node() const
    {
        return selected_node;
    }

    void treeview::set_selected_node(tree_node *value)
    {
        REQUIRE((value == nullptr) || (value->get_tree() == this), error_key_t::item_not_in_collection);

        if(selected_node == value)
        {
            return;
        }

        auto retained = get_retained_owner();
        selected_node = value;
        invalidate();
        emit_node_event(on_selection_changed, value);
    }

    uint64_t treeview::get_scroll_offset() const
    {
        return scroll_offset;
    }

    void treeview::set_scroll_offset(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        uint64_t previous = scroll_offset;
        scroll_offset = min(value, get_maximum_scroll_offset());

        if(previous != scroll_offset)
        {
            notify_viewport_changed();
        }
    }

    uint64_t treeview::get_row_height() const
    {
        return ROW_HEIGHT;
    }

    bool treeview::get_vertical_scrollbar_visible() const
    {
        return get_maximum_scroll_offset() > 0u;
    }

    bool treeview::begin_scrollbar_drag(double local_x, double local_y)
    {
        auto retained_owner = get_retained_owner();
        end_scrollbar_drag();
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double width = rectangle.width;
        double height = rectangle.height;
        double track_left = max(0.0, width - render_style::SCROLLBAR_WIDTH);

        if(((!get_enabled() || !get_visible()) || !get_vertical_scrollbar_visible()) || (((!isfinite(local_x) || !isfinite(local_y)) || (local_x < track_left)) || ((local_x >= width) || ((local_y < 0.0) || (local_y >= height)))))
        {
            return false;
        }

        double thumb_height = get_scrollbar_thumb_height();
        double travel = height - thumb_height;
        double thumb_top = travel * (static_cast<double>(scroll_offset) / static_cast<double>(get_maximum_scroll_offset()));
        uint64_t page = max(uint64_t{1u}, static_cast<uint64_t>(height) / ROW_HEIGHT);

        if(local_y < thumb_top)
        {
            set_scroll_offset(scroll_offset - min(scroll_offset, page));
        }
        else if(local_y >= (thumb_top + thumb_height))
        {
            set_scroll_offset(scroll_offset + min(get_maximum_scroll_offset() - scroll_offset, page));
        }

        scrollbar_drag_start_y = local_y;
        scrollbar_drag_start_top = travel * (static_cast<double>(scroll_offset) / static_cast<double>(get_maximum_scroll_offset()));
        scrollbar_drag = true;
        pressed_index = -1;
        invalidate();
        return true;
    }

    void treeview::update_scrollbar_drag(double local_x, double local_y)
    {
        if((!scrollbar_drag || !isfinite(local_x)) || !isfinite(local_y))
        {
            return;
        }

        double height = scrollpanel::get_unclipped_rectangle(*this).height;
        double travel = height - get_scrollbar_thumb_height();

        if(travel <= numeric_limits<double>::epsilon())
        {
            return;
        }

        double top = clamp(scrollbar_drag_start_top + (local_y - scrollbar_drag_start_y), 0.0, travel);
        double ratio = top / travel;
        uint64_t maximum = get_maximum_scroll_offset();
        set_scroll_offset((ratio >= 1.0) ? maximum : static_cast<uint64_t>(round(ratio * static_cast<double>(maximum))));
    }

    void treeview::end_scrollbar_drag()
    {
        if(scrollbar_drag)
        {
            scrollbar_drag = false;
            invalidate();
        }
    }

    void treeview::process_input(control_input_event_args_t &event)
    {
        auto retained_owner = get_retained_owner();
        selection_control::process_input(event);

        if((event.type == control_input_type_t::scroll) && get_enabled())
        {
            int64_t steps = event.steps;
            uint64_t maximum = get_maximum_scroll_offset();
            uint64_t current = min(scroll_offset, maximum);

            if(steps >= 0)
            {
                uint64_t delta = static_cast<uint64_t>(steps);
                set_scroll_offset(current + min(delta, maximum - current));
            }
            else
            {
                uint64_t delta = static_cast<uint64_t>(-(steps + int64_t{1})) + uint64_t{1u};
                set_scroll_offset(current - min(delta, current));
            }

            return;
        }

        if(event.type == control_input_type_t::pointer_leave)
        {
            hovered_index = -1;
            invalidate();
            return;
        }

        if((event.type == control_input_type_t::pointer_move) || (event.type == control_input_type_t::pointer_down))
        {
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
            double left = event.left - rectangle.left;
            double top = event.top - rectangle.top;
            int64_t row = get_row_at(left, top);

            if(hovered_index != row)
            {
                hovered_index = row;
                invalidate();
            }

            if(event.type == control_input_type_t::pointer_down)
            {
                pressed_index = row;
                pressed_left = left;
            }

            return;
        }

        if((event.type == control_input_type_t::click) && (pressed_index >= 0))
        {
            size_t index = static_cast<size_t>(pressed_index);
            pressed_index = -1;

            if(index >= visible_node_list.size())
            {
                return;
            }

            auto [node, depth] = visible_node_list[index];
            bool glyph = (node->get_node_list().get_size() != 0u) && (pressed_left < ((static_cast<double>(depth) * INDENT_WIDTH) + GLYPH_WIDTH));

            if(event.has_local_position)
            {
                bool release_glyph = (node->get_node_list().get_size() != 0u) && (event.x < ((static_cast<double>(depth) * INDENT_WIDTH) + GLYPH_WIDTH));

                if((get_row_at(event.x, event.y) != static_cast<int64_t>(index)) || (glyph != release_glyph))
                {
                    return;
                }
            }

            if(glyph)
            {
                last_click_node = nullptr;
                node->set_expanded(!node->get_expanded());
            }
            else
            {
                set_selected_node(node.get());

                if(node->get_tree() != this)
                {
                    return;
                }

                auto now = chrono::steady_clock::now();

                if((node.get() == last_click_node) && ((now - last_click_time) <= DOUBLE_CLICK_INTERVAL))
                {
                    emit_node_event(on_node_activated, node.get());
                    last_click_node = nullptr;
                }
                else
                {
                    last_click_node = node.get();
                    last_click_time = now;
                }
            }

            return;
        }

        if(((event.type == control_input_type_t::key_down) && (parse_keyboard_key(event.key) == keyboard_key_t::enter)) && selected_node)
        {
            emit_node_event(on_node_activated, selected_node);
        }
    }

    void treeview::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        context.push_clip(rectangle);
        double row_height = static_cast<double>(ROW_HEIGHT);
        size_t first = static_cast<size_t>(min(scroll_offset, get_maximum_scroll_offset()));
        bool has_scrollbar = get_maximum_scroll_offset() > 0u;
        double content_width = max(0.0, rectangle.width - (has_scrollbar ? render_style::SCROLLBAR_WIDTH : 0.0));

        for(size_t index = first;index < visible_node_list.size();index++)
        {
            double top = rectangle.top + (static_cast<double>(index - first) * row_height);

            if(top >= (rectangle.top + rectangle.height))
            {
                break;
            }

            const auto &[node, depth] = visible_node_list[index];
            render_rectangle_t row{rectangle.left, top, content_width, row_height};

            if(node.get() == selected_node)
            {
                context.fill(row, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }
            else if(static_cast<int64_t>(index) == hovered_index)
            {
                context.fill(row, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
            }

            double indent = static_cast<double>(depth) * INDENT_WIDTH;

            if(node->get_node_list().get_size() != 0u)
            {
                u32string glyph = node->get_expanded() ? U"−" : U"+";
                context.draw_text(glyph, get_font(), render_rectangle_t{rectangle.left + indent, top, GLYPH_WIDTH, row_height}, get_foreground_color(), true);
            }

            double text_left = (rectangle.left + indent) + GLYPH_WIDTH;
            context.draw_text(node->get_text(), get_font(), render_rectangle_t{text_left, top, max(0.0, (rectangle.left + content_width) - text_left), row_height}, get_foreground_color());
        }

        if(has_scrollbar)
        {
            render_rectangle_t track{rectangle.left + content_width, rectangle.top, rectangle.width - content_width, rectangle.height};
            context.fill(track, render_style::SCROLLBAR_TRACK_COLOR);
            double thumb_height = get_scrollbar_thumb_height();
            double progress = static_cast<double>(first) / static_cast<double>(get_maximum_scroll_offset());
            context.fill(render_rectangle_t{track.left, track.top + ((track.height - thumb_height) * progress), track.width, thumb_height}, render_style::SCROLLBAR_THUMB_COLOR);
        }

        context.pop_clip();
        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
    }
}