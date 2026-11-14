#include "treeview.h"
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
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace easyvr
{
    using namespace std;

    treeview::treeview(const u32string &name) : selection_control(name, U"treeview")
    {
    }

    void treeview::validate_node_list(const vector<tree_node_t> &value, set<u32string> &name_set) const
    {
        for(const auto &node : value)
        {
            validate_name(node.name);
            REQUIRE(name_set.insert(node.name).second, error_key_t::duplicate_control_name);
            validate_node_list(node.child_list, name_set);
        }
    }

    void treeview::append_visible_node_list(const vector<tree_node_t> &value, size_t depth)
    {
        for(const auto &node : value)
        {
            visible_node_list.emplace_back(&node, depth);

            if(expanded_name_set.contains(node.name))
            {
                append_visible_node_list(node.child_list, depth + size_t{1u});
            }
        }
    }

    void treeview::rebuild_visible_node_list()
    {
        visible_node_list.clear();
        append_visible_node_list(node_list, size_t{0u});
        set_scroll_offset(scroll_offset);
        hovered_index = -1;
        pressed_index = -1;
        last_click_node.clear();
        invalidate();
    }

    const tree_node_t *treeview::find_node(const u32string &name) const
    {
        vector<const vector<tree_node_t> *> pending{&node_list};

        while(!pending.empty())
        {
            const auto *current = pending.back();
            pending.pop_back();

            for(const auto &node : *current)
            {
                if(node.name == name)
                {
                    return &node;
                }

                pending.push_back(&node.child_list);
            }
        }

        return nullptr;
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

    void treeview::emit_node_event(event_container<event_data_t &> &handler, const u32string &event_name, const u32string &node_name)
    {
        event_data_t event{*this, {}, event_name};
        event.data.insert(U"node", node_name);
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
        last_click_node.clear();
        set_selected_node(U"");
    }

    const vector<tree_node_t> &treeview::get_node_list() const
    {
        return node_list;
    }

    void treeview::set_node_list(vector<tree_node_t> value)
    {
        set<u32string> name_set;
        validate_node_list(value, name_set);
        auto change = get_change_guard();
        node_list = std::move(value);

        for(auto iterator = expanded_name_set.begin();iterator != expanded_name_set.end();)
        {
            if(name_set.contains(*iterator))
            {
                iterator++;
            }
            else
            {
                iterator = expanded_name_set.erase(iterator);
            }
        }

        if(!selected_node.empty() && !name_set.contains(selected_node))
        {
            selected_node.clear();
        }

        rebuild_visible_node_list();
        event_data_t event{*this, {}, U"node_list_changed"};
        on_node_list_changed.call(*this, event);
    }

    const u32string &treeview::get_selected_node() const
    {
        return selected_node;
    }

    void treeview::set_selected_node(const u32string &value)
    {
        REQUIRE(value.empty() || (find_node(value) != nullptr), error_key_t::item_not_in_collection);
        auto change = get_change_guard();
        selected_node = value;
    }

    uint64_t treeview::get_scroll_offset() const
    {
        return scroll_offset;
    }

    void treeview::set_scroll_offset(uint64_t value)
    {
        auto change = get_change_guard();
        scroll_offset = min(value, get_maximum_scroll_offset());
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

    bool treeview::get_node_expanded(const u32string &name) const
    {
        REQUIRE(find_node(name) != nullptr, error_key_t::item_not_in_collection);
        return expanded_name_set.contains(name);
    }

    void treeview::set_node_expanded(const u32string &name, bool value)
    {
        const auto *node = find_node(name);
        REQUIRE(node != nullptr, error_key_t::item_not_in_collection);

        if(node->child_list.empty())
        {
            return;
        }

        bool changed = value ? expanded_name_set.insert(name).second : (expanded_name_set.erase(name) != size_t{0u});

        if(!changed)
        {
            return;
        }

        rebuild_visible_node_list();
        emit_node_event(value ? on_node_expanded : on_node_collapsed, value ? U"node_expanded" : U"node_collapsed", name);
    }

    void treeview::process_input(event_data_t &event)
    {
        selection_control::process_input(event);

        if((event.name == U"scroll") && get_enabled())
        {
            int64_t steps = event.data.get_property<int64_t>(U"steps");
            uint64_t maximum = get_maximum_scroll_offset();
            uint64_t current = min(scroll_offset, maximum);

            if(steps >= 0)
            {
                uint64_t delta = static_cast<uint64_t>(steps);
                set_scroll_offset(current + min(delta, maximum - current));
            }
            else
            {
                uint64_t delta = static_cast<uint64_t>(-(steps + int64_t{1}) + int64_t{1});
                set_scroll_offset(current - min(delta, current));
            }

            return;
        }

        if(event.name == U"pointer_leave")
        {
            hovered_index = -1;
            invalidate();
            return;
        }

        if((event.name == U"pointer_move") || (event.name == U"pointer_down"))
        {
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
            double left = event.data.get_property<double>(U"left") - rectangle.left;
            double top = event.data.get_property<double>(U"top") - rectangle.top;
            int64_t row = get_row_at(left, top);

            if(hovered_index != row)
            {
                hovered_index = row;
                invalidate();
            }

            if(event.name == U"pointer_down")
            {
                pressed_index = row;
                pressed_left = left;
            }

            return;
        }

        if((event.name == U"click") && (pressed_index >= 0))
        {
            size_t index = static_cast<size_t>(pressed_index);
            pressed_index = -1;

            if(index >= visible_node_list.size())
            {
                return;
            }

            const auto &[node, depth] = visible_node_list[index];
            u32string name = node->name;
            bool glyph = !node->child_list.empty() && (pressed_left < ((static_cast<double>(depth) * INDENT_WIDTH) + GLYPH_WIDTH));

            if(glyph)
            {
                last_click_node.clear();
                set_node_expanded(name, !get_node_expanded(name));
            }
            else
            {
                set_selected_node(name);
                auto now = chrono::steady_clock::now();

                if((name == last_click_node) && ((now - last_click_time) <= DOUBLE_CLICK_INTERVAL))
                {
                    emit_node_event(on_node_activated, U"node_activated", name);
                    last_click_node.clear();
                }
                else
                {
                    last_click_node = name;
                    last_click_time = now;
                }
            }

            return;
        }

        if(((event.name == U"key_down") && (event.data.get_property<u32string>(U"key") == U"Enter")) && !selected_node.empty())
        {
            emit_node_event(on_node_activated, U"node_activated", selected_node);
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

            if(node->name == selected_node)
            {
                context.fill(row, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }
            else if(static_cast<int64_t>(index) == hovered_index)
            {
                context.fill(row, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
            }

            double indent = static_cast<double>(depth) * INDENT_WIDTH;

            if(!node->child_list.empty())
            {
                u32string glyph = expanded_name_set.contains(node->name) ? U"−" : U"+";
                context.draw_text(glyph, get_font(), render_rectangle_t{rectangle.left + indent, top, GLYPH_WIDTH, row_height}, get_foreground_color(), true);
            }

            double text_left = (rectangle.left + indent) + GLYPH_WIDTH;
            context.draw_text(node->text, get_font(), render_rectangle_t{text_left, top, max(0.0, (rectangle.left + content_width) - text_left), row_height}, get_foreground_color());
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

    void treeview::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        selection_control::get_property_container(result);
    }

    void treeview::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        selection_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void treeview::process_property_change(event_data_t &event)
    {
        selection_control::process_property_change(event);

        if(event.data.get_property<u32string>(U"property") == U"selected_node")
        {
            on_selection_changed.call(*this, event);
        }

        if(event.data.get_property<u32string>(U"property") == U"scroll_offset")
        {
            on_scroll_offset_changed.call(*this, event);
        }
    }
}