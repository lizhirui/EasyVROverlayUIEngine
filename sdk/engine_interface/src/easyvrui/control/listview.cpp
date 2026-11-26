#include "listview.h"
#include "common/grapheme_map.h"
#include "common/keyboard_key.h"
#include "common/require.h"
#include "render/render_style.h"
#include "scrollpanel.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    listview::layout_t listview::get_layout() const
    {
        const auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        layout_t layout;
        layout.width = max(0.0, rectangle.width);
        layout.height = max(0.0, rectangle.height);
        layout.header = min(static_cast<double>(header_height), layout.height);
        double body = layout.height - layout.header;
        double total_width = static_cast<double>(column_offset.back());
        uint64_t count = static_cast<uint64_t>(item_list.get_size());
        double bar = render_style::SCROLLBAR_WIDTH;
        bool horizontal = total_width > layout.width;

        auto get_visible_count = [&](bool show_horizontal)
        {
            return max(uint64_t{1u}, static_cast<uint64_t>(max(0.0, body - (show_horizontal ? bar : 0.0)) / static_cast<double>(row_height)));
        };

        bool vertical = count > get_visible_count(horizontal);
        layout.body_width = max(0.0, layout.width - (vertical ? bar : 0.0));
        horizontal = total_width > layout.body_width;
        layout.body_height = max(0.0, body - (horizontal ? bar : 0.0));
        layout.visible_count = get_visible_count(horizontal);
        layout.row_maximum = count - min(count, layout.visible_count);
        layout.column_maximum = column_offset.back() - min(column_offset.back(), static_cast<uint64_t>(layout.body_width));
        return layout;
    }

    render_rectangle_t listview::get_scrollbar_track(const layout_t &layout, bool vertical) const
    {
        if(vertical)
        {
            return {layout.body_width, layout.header, layout.width - layout.body_width, layout.body_height};
        }

        double top = layout.header + layout.body_height;
        return {0.0, top, layout.body_width, layout.height - top};
    }

    render_rectangle_t listview::get_scrollbar_thumb(const layout_t &layout, bool vertical) const
    {
        auto track = get_scrollbar_track(layout, vertical);
        uint64_t maximum = vertical ? layout.row_maximum : layout.column_maximum;
        double length = vertical ? track.height : track.width;
        double total = vertical ? (static_cast<double>(item_list.get_size()) * static_cast<double>(row_height)) : static_cast<double>(column_offset.back());
        double thumb = (total > 0.0) ? min(length, max(render_style::SCROLLBAR_MINIMUM_THUMB_SIZE, (length * length) / total)) : length;
        uint64_t offset = vertical ? scroll_offset : horizontal_offset;
        double start = (maximum == 0u) ? 0.0 : ((length - thumb) * (static_cast<double>(min(offset, maximum)) / static_cast<double>(maximum)));
        return vertical ? render_rectangle_t{track.left, track.top + start, track.width, thumb} : render_rectangle_t{track.left + start, track.top, thumb, track.height};
    }

    optional<size_t> listview::get_column_at(double left, double top) const
    {
        auto layout = get_layout();

        if((!isfinite(left) || !isfinite(top)) || (((left < 0.0) || (left >= layout.body_width)) || ((top < 0.0) || (top >= layout.header))))
        {
            return nullopt;
        }

        auto coordinate = static_cast<uint64_t>(left) + horizontal_offset;
        auto next = ranges::upper_bound(column_offset, coordinate);
        return (next == column_offset.end()) ? nullopt : optional<size_t>{static_cast<size_t>(next - column_offset.begin()) - size_t{1u}};
    }

    uint64_t listview::get_horizontal_scroll_offset() const
    {
        return horizontal_offset;
    }

    void listview::set_horizontal_scroll_offset(uint64_t value)
    {
        uint64_t next = min(value, get_layout().column_maximum);

        if(horizontal_offset != next)
        {
            horizontal_offset = next;
            notify_viewport_changed();
        }
    }

    void listview::reveal_item(size_t index)
    {
        uint64_t row = static_cast<uint64_t>(index);
        uint64_t count = get_visible_row_count();

        if(row < scroll_offset)
        {
            set_scroll_offset(row);
        }
        else if((row - scroll_offset) >= count)
        {
            set_scroll_offset((row - count) + uint64_t{1u});
        }
    }

    void listview::notify_column_list_changed(bool emit, const shared_ptr<listview_column> &column, size_t index)
    {
        auto retained = get_retained_owner();

        if(emit)
        {
            hover_column.reset();
            pressed_column.reset();

            if(drag_type == drag_type_t::column)
            {
                end_scrollbar_drag();
            }
        }

        column_offset.resize(column_list.get_size() + size_t{1u});

        for(size_t column_index = 0u;column_index < column_list.get_size();column_index++)
        {
            column_offset[column_index + size_t{1u}] = column_offset[column_index] + column_list[column_index]->get_width();
        }

        refresh_layout();
        invalidate();

        if(emit)
        {
            listview_column_event_args_t event{{}, column, index};
            on_column_list_changed.call(*this, event);
        }
    }

    void listview::notify_column_width_changed(listview_column &column)
    {
        auto retained = get_retained_owner();
        size_t index = column_list.get_index(column);
        notify_column_list_changed(false);
        listview_column_event_args_t event{{}, column_list[index], index};
        on_column_width_changed.call(*this, event);
    }

    void listview::notify_item_list_changed(const shared_ptr<listview_item> &item, size_t index)
    {
        auto retained = get_retained_owner();
        auto remaining = selected_item_list;

        erase_if(remaining, [this](const shared_ptr<listview_item> &item)
        {
            return !item_list.contains(*item);
        });

        auto current = selected_item;

        if(current && !item_list.contains(*current))
        {
            current = remaining.empty() ? nullptr : remaining.back();
        }

        hover_row.reset();
        pressed_row.reset();
        last_click.reset();

        if(auto start = anchor.lock(); start && !item_list.contains(*start))
        {
            anchor.reset();
        }

        update_selection(move(current), move(remaining));
        refresh_layout();
        invalidate();
        listview_item_event_args_t event{{}, item, index};
        on_item_list_changed.call(*this, event);
    }

    void listview::update_selection(shared_ptr<listview_item> item, vector<shared_ptr<listview_item>> value)
    {
        auto retained = get_retained_owner();
        int64_t previous = selected_index;
        int64_t next = item ? static_cast<int64_t>(item_list.get_index(*item)) : int64_t{-1};
        bool changed = (previous != next) || ((selected_item != item) || (selected_item_list != value));
        selected_item = move(item);
        selected_item_list = move(value);
        selected_index = next;
        notify_property_changed(U"selected_index", previous, next);

        if(changed)
        {
            invalidate();
            event_args_t event;
            on_selection_changed.call(*this, event);
        }
    }

    void listview::activate_item(size_t index, bool extend, bool toggle)
    {
        auto retained = get_retained_owner();
        auto clicked = item_list[index];
        auto target = clicked;
        auto first = anchor.lock();
        vector<shared_ptr<listview_item>> next;

        if(multi_select && (extend && (first && item_list.contains(*first))))
        {
            size_t other = item_list.get_index(*first);
            auto begin = item_list.item_list.begin() + static_cast<ptrdiff_t>(min(index, other));
            auto end = item_list.item_list.begin() + static_cast<ptrdiff_t>(max(index, other) + size_t{1u});
            next.assign(begin, end);
        }
        else if(multi_select && toggle)
        {
            next = selected_item_list;
            auto found = ranges::find(next, target);
            anchor = target;

            if(found == next.end())
            {
                next.push_back(target);
            }
            else
            {
                next.erase(found);
                target = next.empty() ? nullptr : next.back();
            }
        }
        else
        {
            anchor = target;
            next.push_back(target);
        }

        update_selection(move(target), move(next));

        if(!get_disposed() && item_list.contains(*clicked))
        {
            reveal_item(item_list.get_index(*clicked));
        }
    }

    bool listview::begin_scrollbar_drag(double left, double top)
    {
        auto layout = get_layout();
        auto column = get_column_at(left, top);

        if(column)
        {
            auto edge = static_cast<double>(column_offset[(*column) + size_t{1u}]) - static_cast<double>(horizontal_offset);
            auto start = static_cast<double>(column_offset[*column]) - static_cast<double>(horizontal_offset);
            bool previous_edge = ((*column) > 0u) && (abs(left - start) < abs(left - edge));

            if(abs(left - (previous_edge ? start : edge)) <= RESIZE_MARGIN)
            {
                resize_column = (*column) - (previous_edge ? size_t{1u} : size_t{0u});
                resize_width = column_list[resize_column]->get_width();
                drag_origin = left;
                drag_type = drag_type_t::column;
                return true;
            }
        }

        for(bool vertical : {true, false})
        {
            uint64_t maximum = vertical ? layout.row_maximum : layout.column_maximum;
            auto track = get_scrollbar_track(layout, vertical);

            if((maximum == 0u) || (((left < track.left) || (left >= (track.left + track.width))) || ((top < track.top) || (top >= (track.top + track.height)))))
            {
                continue;
            }

            auto thumb = get_scrollbar_thumb(layout, vertical);
            double position = vertical ? top : left;
            double start = vertical ? thumb.top : thumb.left;
            double length = vertical ? thumb.height : thumb.width;
            drag_offset = ((position >= start) && (position < (start + length))) ? (position - start) : (length * 0.5);
            drag_type = vertical ? drag_type_t::vertical : drag_type_t::horizontal;
            update_scrollbar_drag(left, top);
            return true;
        }

        return false;
    }

    void listview::update_scrollbar_drag(double left, double top)
    {
        if((drag_type == drag_type_t::none) || (!isfinite(left) || !isfinite(top)))
        {
            return;
        }

        if(drag_type == drag_type_t::column)
        {
            if(resize_column < column_list.get_size())
            {
                uint64_t maximum = static_cast<uint64_t>(numeric_limits<int64_t>::max()) - (column_offset.back() - column_list[resize_column]->get_width());
                double width = static_cast<double>(resize_width) + (left - drag_origin);
                column_list[resize_column]->set_width((width >= static_cast<double>(maximum)) ? maximum : static_cast<uint64_t>(max(1.0, round(width))));
            }

            return;
        }

        auto layout = get_layout();
        bool vertical = drag_type == drag_type_t::vertical;
        auto track = get_scrollbar_track(layout, vertical);
        auto thumb = get_scrollbar_thumb(layout, vertical);
        double travel = vertical ? (track.height - thumb.height) : (track.width - thumb.width);
        double local = vertical ? (top - track.top) : (left - track.left);
        double ratio = (travel > 0.0) ? clamp((local - drag_offset) / travel, 0.0, 1.0) : 0.0;
        uint64_t maximum = vertical ? layout.row_maximum : layout.column_maximum;
        uint64_t value = (ratio >= 1.0) ? maximum : static_cast<uint64_t>(round(ratio * static_cast<double>(maximum)));

        if(vertical)
        {
            set_scroll_offset(value);
        }
        else
        {
            set_horizontal_scroll_offset(value);
        }
    }

    void listview::end_scrollbar_drag()
    {
        drag_type = drag_type_t::none;
    }

    void listview::render_text(render_context &context, const u32string &value, const render_rectangle_t &rectangle) const
    {
        if(value.empty() || (rectangle.width <= 0.0))
        {
            return;
        }

        if(context.measure(value, get_font()) <= rectangle.width)
        {
            context.draw_text(value, get_font(), rectangle, context.get_foreground(*this));
            return;
        }

        const u32string ELLIPSIS = U"…";

        if(context.measure(ELLIPSIS, get_font()) > rectangle.width)
        {
            return;
        }

        grapheme_map grapheme(value);
        const auto &boundary = grapheme.get_boundary_list();
        size_t low = 0u;
        size_t high = boundary.size() - size_t{1u};

        while(low < high)
        {
            size_t probe = low + (((high - low) + size_t{1u}) / size_t{2u});
            auto text = value.substr(0u, static_cast<size_t>(boundary[probe])) + ELLIPSIS;

            if(context.measure(text, get_font()) <= rectangle.width)
            {
                low = probe;
            }
            else
            {
                high = probe - size_t{1u};
            }
        }

        context.draw_text(value.substr(0u, static_cast<size_t>(boundary[low])) + ELLIPSIS, get_font(), rectangle, context.get_foreground(*this));
    }

    void listview::render_cell(render_context &context, const listview_item &item, size_t column, render_rectangle_t rectangle) const
    {
        auto area = context.get_inset_rectangle(rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);

        if((column == 0u) && item.get_icon())
        {
            double size = max(0.0, min(rectangle.width, rectangle.height) - (ICON_PADDING * 2.0));

            if(size > 0.0)
            {
                context.draw_image(*item.get_icon(), {rectangle.left + ICON_PADDING, rectangle.top + ICON_PADDING, size, size});
                area.left += size + ICON_PADDING;
                area.width = max(0.0, area.width - (size + ICON_PADDING));
            }
        }

        if(column < item.get_cell_list().get_size())
        {
            render_text(context, item.get_cell_list()[column], area);
        }
    }

    uint64_t listview::get_scroll_offset() const
    {
        return scroll_offset;
    }

    uint64_t listview::get_maximum_scroll_offset() const
    {
        return get_layout().row_maximum;
    }

    void listview::set_scroll_offset(uint64_t value)
    {
        uint64_t next = min(value, get_maximum_scroll_offset());

        if(next != scroll_offset)
        {
            scroll_offset = next;
            hover_row.reset();
            pressed_row.reset();
            notify_viewport_changed();
        }
    }

    void listview::refresh_layout()
    {
        selection_control::refresh_layout();
        set_scroll_offset(scroll_offset);
        set_horizontal_scroll_offset(horizontal_offset);
    }

    void listview::process_input(control_input_event_args_t &event)
    {
        auto retained = get_retained_owner();
        selection_control::process_input(event);

        if(!get_enabled())
        {
            return;
        }

        if(event.type == control_input_type_t::pointer_leave)
        {
            hover_row.reset();
            hover_column.reset();
            invalidate();
        }
        else if((event.type == control_input_type_t::pointer_move) || (event.type == control_input_type_t::pointer_down))
        {
            auto box = scrollpanel::get_unclipped_rectangle(*this);
            double left = event.left - box.left;
            double top = event.top - box.top;
            auto row = get_item_index_at(left, top);
            auto column = get_column_at(left, top);

            if((row != hover_row) || (column != hover_column))
            {
                hover_row = row;
                hover_column = column;
                invalidate();
            }

            if(event.type == control_input_type_t::pointer_down)
            {
                pressed_row = row;
                pressed_column = column;
            }
        }
        else if(event.type == control_input_type_t::click)
        {
            auto row = exchange(pressed_row, nullopt);
            auto column = exchange(pressed_column, nullopt);
            auto current_column = event.has_local_position ? get_column_at(event.x, event.y) : hover_column;

            if((column && (current_column == column)) && ((*column) < column_list.get_size()))
            {
                listview_column_event_args_t column_event{{}, column_list[*column], *column};
                on_column_click.call(*this, column_event);
            }
            else if((row && (hover_row == row)) && ((*row) < item_list.get_size()))
            {
                bool extend = event.shift;
                bool toggle = event.ctrl;
                auto clicked = item_list[*row];
                activate_item(*row, extend, toggle);
                auto now = chrono::steady_clock::now();

                if((!extend && !toggle) && ((clicked == last_click.lock()) && ((now - last_click_time) <= DOUBLE_CLICK_INTERVAL)))
                {
                    last_click.reset();

                    if(item_list.contains(*clicked))
                    {
                        listview_item_event_args_t row_event{{}, clicked, item_list.get_index(*clicked)};
                        on_row_double_click.call(*this, row_event);
                    }
                }
                else
                {
                    last_click = clicked;
                    last_click_time = now;
                }
            }
        }
        else if(event.type == control_input_type_t::scroll)
        {
            int64_t step = event.steps;
            bool horizontal = event.horizontal;
            auto layout = get_layout();
            uint64_t maximum = horizontal ? layout.column_maximum : layout.row_maximum;
            uint64_t offset = min(horizontal ? horizontal_offset : scroll_offset, maximum);
            uint64_t distance = (step < 0) ? (static_cast<uint64_t>(-(step + int64_t{1})) + uint64_t{1u}) : static_cast<uint64_t>(step);
            uint64_t next = (step < 0) ? (offset - min(offset, distance)) : (offset + min(maximum - offset, distance));

            if(horizontal)
            {
                set_horizontal_scroll_offset(next);
            }
            else
            {
                set_scroll_offset(next);
            }
        }
        else if((event.type == control_input_type_t::key_down) && (item_list.get_size() != 0u))
        {
            auto key = parse_keyboard_key(event.key);
            size_t current = (selected_index < 0) ? 0u : static_cast<size_t>(selected_index);
            size_t last = item_list.get_size() - size_t{1u};
            size_t page = static_cast<size_t>(get_visible_row_count());
            size_t next = current;

            if((key == keyboard_key_t::enter) || (key == keyboard_key_t::f2))
            {
                if(selected_item)
                {
                    listview_item_event_args_t activation{{}, selected_item, current};
                    on_row_double_click.call(*this, activation);
                    event.handled = true;
                }

                return;
            }
            else if(key == keyboard_key_t::up)
            {
                next = current - min(current, size_t{1u});
            }
            else if(key == keyboard_key_t::down)
            {
                next = (selected_index < 0) ? 0u : min(last, current + size_t{1u});
            }
            else if(key == keyboard_key_t::home)
            {
                next = 0u;
            }
            else if(key == keyboard_key_t::end)
            {
                next = last;
            }
            else if(key == keyboard_key_t::page_up)
            {
                next = current - min(current, page);
            }
            else if(key == keyboard_key_t::page_down)
            {
                next = current + min(last - current, page);
            }
            else
            {
                return;
            }

            bool extend = event.shift;
            activate_item(next, extend, false);
        }
    }

    void listview::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        auto layout = get_layout();
        context.fill(rectangle, get_background_color());
        context.fill({rectangle.left, rectangle.top, layout.width, layout.header}, render_style::WINDOW_BACKGROUND_COLOR);
        auto first = ranges::upper_bound(column_offset, horizontal_offset);
        size_t first_column = static_cast<size_t>(first - column_offset.begin()) - size_t{1u};
        double right = rectangle.left + layout.body_width;
        double top = rectangle.top + layout.header;
        double bottom = top + layout.body_height;
        context.push_clip({rectangle.left, rectangle.top, layout.body_width, layout.header});

        for(size_t column = first_column;(column < column_list.get_size()) && (layout.header > 0.0);column++)
        {
            double left = rectangle.left + (static_cast<double>(column_offset[column]) - static_cast<double>(horizontal_offset));

            if(left >= right)
            {
                break;
            }

            render_rectangle_t cell{left, rectangle.top, static_cast<double>(column_list[column]->get_width()), layout.header};
            context.fill(cell, (hover_column == column) ? render_style::HOVERED_ITEM_BACKGROUND_COLOR : render_style::WINDOW_BACKGROUND_COLOR);
            context.outline(cell, render_style::ITEM_LIST_OUTLINE_COLOR);
            context.push_clip(cell);
            render_text(context, column_list[column]->get_text(), context.get_inset_rectangle(cell, render_style::TEXT_HORIZONTAL_PADDING, 0.0));
            context.pop_clip();
        }

        context.pop_clip();
        context.push_clip({rectangle.left, top, layout.body_width, layout.body_height});
        double height = static_cast<double>(row_height);

        for(size_t row = static_cast<size_t>(min(scroll_offset, layout.row_maximum));(row < item_list.get_size()) && (top < bottom);row++)
        {
            const auto &item = item_list[row];
            bool selected = ranges::find(selected_item_list, item) != selected_item_list.end();

            if(selected || (hover_row == row))
            {
                context.fill({rectangle.left, top, layout.body_width, height}, selected ? render_style::SELECTED_ITEM_BACKGROUND_COLOR : render_style::HOVERED_ITEM_BACKGROUND_COLOR);
            }

            for(size_t column = first_column;column < column_list.get_size();column++)
            {
                double left = rectangle.left + (static_cast<double>(column_offset[column]) - static_cast<double>(horizontal_offset));

                if(left >= right)
                {
                    break;
                }

                render_rectangle_t cell{left, top, static_cast<double>(column_list[column]->get_width()), height};
                context.push_clip(cell);
                render_cell(context, *item, column, cell);
                context.pop_clip();
            }

            top += height;
        }

        context.pop_clip();

        for(bool vertical : {true, false})
        {
            uint64_t maximum = vertical ? layout.row_maximum : layout.column_maximum;

            if(maximum != 0u)
            {
                auto track = get_scrollbar_track(layout, vertical);
                auto thumb = get_scrollbar_thumb(layout, vertical);
                track.left += rectangle.left;
                track.top += rectangle.top;
                thumb.left += rectangle.left;
                thumb.top += rectangle.top;
                context.fill(track, render_style::SCROLLBAR_TRACK_COLOR);
                context.fill(thumb, render_style::SCROLLBAR_THUMB_COLOR);
            }
        }

        context.outline(rectangle, get_focused() ? render_style::FOCUSED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR);
    }

    listview::listview(const u32string &name) : selection_control(name, U"listview"), column_list(*this), item_list(*this)
    {
        set_background_color(render_style::INPUT_BACKGROUND_COLOR);
    }

    listview_column_collection &listview::get_column_list()
    {
        return column_list;
    }

    const listview_column_collection &listview::get_column_list() const
    {
        return column_list;
    }

    listview_item_collection &listview::get_item_list()
    {
        return item_list;
    }

    const listview_item_collection &listview::get_item_list() const
    {
        return item_list;
    }

    bool listview::is_focusable() const
    {
        return true;
    }

    bool listview::is_blank_at(double left, double top) const
    {
        auto layout = get_layout();
        return (((left >= 0.0) && (left < layout.body_width)) && ((top >= layout.header) && (top < (layout.header + layout.body_height)))) && !get_item_index_at(left, top);
    }

    void listview::clear_selection()
    {
        anchor.reset();
        last_click.reset();
        update_selection({}, {});
    }

    void listview::select_item(size_t index, bool extend, bool toggle)
    {
        REQUIRE(index < item_list.get_size(), error_key_t::selected_item_index_out_of_range);
        activate_item(index, extend, toggle);
    }

    int64_t listview::get_selected_index() const
    {
        return selected_index;
    }

    void listview::set_selected_index(int64_t value)
    {
        REQUIRE((value >= -1) && (value < static_cast<int64_t>(item_list.get_size())), error_key_t::selected_item_index_out_of_range);

        if(value == -1)
        {
            clear_selection();
        }
        else
        {
            activate_item(static_cast<size_t>(value), false, false);
        }
    }

    listview_item *listview::get_selected_item() const
    {
        return selected_item.get();
    }

    void listview::set_selected_item(listview_item *value)
    {
        set_selected_index(value ? static_cast<int64_t>(item_list.get_index(*value)) : int64_t{-1});
    }

    const vector<shared_ptr<listview_item>> &listview::get_selected_item_list() const
    {
        return selected_item_list;
    }

    bool listview::get_multi_select() const
    {
        return multi_select;
    }

    void listview::set_multi_select(bool value)
    {
        multi_select = value;

        if(!value && (selected_item_list.size() > 1u))
        {
            update_selection(selected_item, {selected_item});
        }
    }

    uint64_t listview::get_row_height() const
    {
        return row_height;
    }

    void listview::set_row_height(uint64_t value)
    {
        auto retained = get_retained_owner();
        REQUIRE(value > 0u, error_key_t::positive_rect_required);
        uint64_t previous = exchange(row_height, value);
        refresh_layout();
        notify_property_changed(U"row_height", previous, row_height, &on_row_height_changed);
    }

    uint64_t listview::get_header_height() const
    {
        return header_height;
    }

    void listview::set_header_height(uint64_t value)
    {
        auto retained = get_retained_owner();
        uint64_t previous = exchange(header_height, value);
        refresh_layout();
        notify_property_changed(U"header_height", previous, header_height, &on_header_height_changed);
    }

    uint64_t listview::get_visible_row_count() const
    {
        return get_layout().visible_count;
    }

    bool listview::get_vertical_scrollbar_visible() const
    {
        return get_layout().row_maximum > 0u;
    }

    bool listview::get_horizontal_scrollbar_visible() const
    {
        return get_layout().column_maximum > 0u;
    }

    optional<size_t> listview::get_item_index_at(double left, double top) const
    {
        auto layout = get_layout();

        if((!isfinite(left) || !isfinite(top)) || (((left < 0.0) || (left >= layout.body_width)) || ((top < layout.header) || (top >= (layout.header + layout.body_height)))))
        {
            return nullopt;
        }

        size_t index = static_cast<size_t>(min(scroll_offset, layout.row_maximum)) + static_cast<size_t>((top - layout.header) / static_cast<double>(row_height));
        return (index < item_list.get_size()) ? optional<size_t>{index} : nullopt;
    }
}