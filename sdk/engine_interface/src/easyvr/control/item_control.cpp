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

namespace easyvr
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
        auto change = get_change_guard();
        item_list.assign(value);
    }

    void item_control::handle_item_list_changed()
    {
        auto change = get_change_guard();

        if(selected_index >= static_cast<int64_t>(item_list.get_size()))
        {
            selected_index = NO_SELECTION_INDEX;
        }

        scroll_offset = 0u;
    }

    int64_t item_control::get_selected_index() const
    {
        return selected_index;
    }

    void item_control::set_selected_index(int64_t value)
    {
        auto change = get_change_guard();
        REQUIRE((value >= NO_SELECTION_INDEX) && (value < static_cast<int64_t>(item_list.get_size())), error_key_t::selected_item_index_out_of_range);
        selected_index = value;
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
        auto change = get_change_guard();
        scroll_offset = min(value, get_maximum_scroll_offset());
    }

    uint64_t item_control::get_row_height() const
    {
        return row_height;
    }

    void item_control::set_row_height(uint64_t value)
    {
        auto change = get_change_guard();
        REQUIRE(value > 0u, error_key_t::positive_row_height_required);
        row_height = value;
        scroll_offset = min(scroll_offset, get_maximum_scroll_offset());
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

    void item_control::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        selection_control::get_property_container(result);
    }

    void item_control::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();

        set_property_value(error_list, [&]()
        {
            REQUIRE(!property_map.contains(U"selected_item"), error_key_t::unknown_property, "selected_item");
        });

        selection_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void item_control::process_property_change(event_data_t &event)
    {
        selection_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"selected_index")
        {
            on_selected_index_changed.call(*this, event);
        }

        if(key == U"item_list")
        {
            on_item_list_changed.call(*this, event);
        }

        if(key == U"scroll_offset")
        {
            on_scroll_offset_changed.call(*this, event);
        }

        if(key == U"row_height")
        {
            on_row_height_changed.call(*this, event);
        }
    }

    void item_control::process_change_completed(const property_container &previous, const property_container &current)
    {
        selection_control::process_change_completed(previous, current);

        if(previous.get_value(U"selected_index") == current.get_value(U"selected_index"))
        {
            return;
        }

        event_data_t event{*this, {}, U"selection_changed"};
        event.data.insert(U"selected", current.get_value(U"selected_index"));
        on_selection_changed.call(*this, event);
    }
}