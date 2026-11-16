#include "item_control.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace easyvrui
{
    using namespace std;

    item_control::item_control(const u32string &name, const u32string &type) : selection_control(name, type), item_list(*this)
    {
    }

    bool item_control::is_focusable() const
    {
        return true;
    }

    const vector<u32string> &item_control::get_item_list() const
    {
        return item_list.get_item_list();
    }

    void item_control::set_item_list(const vector<u32string> &value)
    {
        auto retained_owner = get_retained_owner();
        item_list.assign(value);
    }

    void item_control::handle_item_list_changed(const vector<u32string> &previous)
    {
        auto retained_owner = get_retained_owner();
        int64_t previous_index = selected_index;
        u32string previous_item = ((previous_index >= 0) && (static_cast<size_t>(previous_index) < previous.size())) ? previous[static_cast<size_t>(previous_index)] : u32string{};
        uint64_t previous_scroll = scroll_offset;
        refresh_item_list();
        notify_item_list_changed(previous, previous_index, previous_item, previous_scroll);
    }

    int64_t item_control::get_selected_index() const
    {
        return selected_index;
    }

    void item_control::set_selected_index(int64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((value >= NO_SELECTION_INDEX) && (value < static_cast<int64_t>(item_list.get_size())), error_key_t::selected_item_index_out_of_range);
        int64_t previous = selected_index;
        auto previous_item = get_selected_item();
        selected_index = value;
        notify_selection_changed(previous, previous_item, selected_index, get_selected_item());
    }

    u32string item_control::get_selected_item() const
    {
        if(selected_index == NO_SELECTION_INDEX)
        {
            return {};
        }

        return item_list.get_item(static_cast<size_t>(selected_index));
    }

    void item_control::clear_selection()
    {
        set_selected_index(NO_SELECTION_INDEX);
    }

    uint64_t item_control::get_maximum_scroll_offset() const
    {
        return numeric_limits<uint64_t>::max();
    }

    uint64_t item_control::get_scroll_offset() const
    {
        return min(scroll_offset, get_maximum_scroll_offset());
    }

    void item_control::set_scroll_offset(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        uint64_t previous = scroll_offset;
        scroll_offset = min(value, get_maximum_scroll_offset());
        notify_property_changed(U"scroll_offset", previous, scroll_offset, &on_scroll_offset_changed);
    }

    uint64_t item_control::get_row_height() const
    {
        return row_height;
    }

    void item_control::set_row_height(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE(value > 0u, error_key_t::positive_row_height_required);
        uint64_t previous = row_height;

        if(row_height == value)
        {
            return;
        }

        row_height = value;
        refresh_layout();
        notify_property_changed(U"row_height", previous, value, &on_row_height_changed);
    }

    void item_control::render_item_list(render_context &context, const render_rectangle_t &rectangle) const
    {
        context.fill(rectangle, get_background_color());
        context.push_clip(rectangle);
        double row = static_cast<double>(get_row_height());
        int64_t selected = get_selected_index();
        const auto &value_list = item_list.get_item_list();
        size_t offset = static_cast<size_t>(min(get_scroll_offset(), static_cast<uint64_t>(value_list.size())));
        int64_t hover = context.get_hovered_item(*this);

        for(size_t index = offset;index < value_list.size();index++)
        {
            double top_offset = static_cast<double>(index - offset) * row;

            if(top_offset >= rectangle.height)
            {
                break;
            }

            double top = rectangle.top + top_offset;
            render_rectangle_t item_rectangle{rectangle.left, top, rectangle.width, row};

            if((selected >= 0) && (index == static_cast<size_t>(selected)))
            {
                context.fill(item_rectangle, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }

            if((hover >= 0) && (index == static_cast<size_t>(hover)))
            {
                context.fill(item_rectangle, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
            }

            auto text_rectangle = context.get_inset_rectangle(item_rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
            context.draw_text(value_list[index], get_font(), text_rectangle, get_foreground_color());
        }

        context.pop_clip();
        context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
    }

    void item_control::refresh_item_list()
    {
        if(selected_index >= static_cast<int64_t>(item_list.get_size()))
        {
            selected_index = NO_SELECTION_INDEX;
        }

        scroll_offset = 0u;
        refresh_layout();
    }

    void item_control::notify_selection_changed(int64_t previous_index, const u32string &previous_item, int64_t next_index, const u32string &next_item)
    {
        auto retained_owner = get_retained_owner();
        auto changed = notify_property_changed(U"selected_index", previous_index, next_index, &on_selected_index_changed);
        notify_property_changed(U"selected_item", previous_item, next_item);

        if(changed)
        {
            event_data_t event{*this, {}, U"selection_changed"};
            event.data.insert(U"selected", next_index);
            on_selection_changed.call(*this, event);
        }
    }

    void item_control::notify_item_list_changed(const vector<u32string> &previous, int64_t previous_index, const u32string &previous_item, uint64_t previous_scroll)
    {
        auto retained_owner = get_retained_owner();
        auto next = get_item_list();
        int64_t next_index = selected_index;
        auto next_item = get_selected_item();
        uint64_t next_scroll = scroll_offset;
        notify_property_changed(U"item_list", previous, next, &on_item_list_changed);
        notify_property_changed(U"scroll_offset", previous_scroll, next_scroll, &on_scroll_offset_changed);
        notify_selection_changed(previous_index, previous_item, next_index, next_item);
    }

    void item_control::refresh_layout()
    {
        auto retained_owner = get_retained_owner();
        selection_control::refresh_layout();
        uint64_t previous = scroll_offset;
        scroll_offset = min(scroll_offset, get_maximum_scroll_offset());
        notify_property_changed(U"scroll_offset", previous, scroll_offset, &on_scroll_offset_changed);
    }

    void item_control::scroll_into_view(uint64_t index)
    {
        uint64_t count = static_cast<uint64_t>(get_item_list().size());

        if(index >= count)
        {
            return;
        }

        auto retained = get_retained_owner();
        uint64_t height = get_rect().height;
        uint64_t row_height = get_row_height();
        uint64_t visible_count = max(uint64_t{1u}, (row_height == 0u) ? uint64_t{1u} : (height / row_height));
        uint64_t first = get_scroll_offset();

        if(index < first)
        {
            set_scroll_offset(index);
        }
        else if((index - first) >= visible_count)
        {
            set_scroll_offset((index - visible_count) + uint64_t{1u});
        }
    }

    view_state item_control::capture_view_state() const
    {
        return view_state::create_item(get_scroll_offset());
    }

    void item_control::restore_view_state(const view_state &value)
    {
        if(value.get_empty())
        {
            return;
        }

        auto retained = get_retained_owner();
        auto position = value.get_item_position();
        set_scroll_offset(position[0u]);
    }

    uint64_t item_control::get_first_visible_index() const
    {
        return std::min(get_scroll_offset(), get_maximum_scroll_offset());
    }

    bool item_control::get_vertical_scrollbar_visible() const
    {
        return false;
    }

    bool item_control::begin_scrollbar_drag(double, double)
    {
        return false;
    }

    void item_control::update_scrollbar_drag(double, double)
    {
    }

    void item_control::end_scrollbar_drag()
    {
    }
}