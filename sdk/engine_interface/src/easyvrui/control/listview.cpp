#include "listview.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    listview::listview(const u32string &name) : grid(name, U"listview")
    {
        set_selection_mode(grid_selection_mode_t::row);
        set_read_only(true);
        set_data_provider(0u, [this](uint64_t row, uint64_t column) -> grid_value_t
        {
            const auto &cell_list = row_list[static_cast<size_t>(row)].cell_list;
            return (column < static_cast<uint64_t>(cell_list.size())) ? cell_list[static_cast<size_t>(column)] : u32string{};
        });

        on_cell_double_click.add([this](control_base &, event_data_t &source)
        {
            auto retained_owner = get_retained_owner();
            event_data_t event{*this, {}, U"row_double_click"};
            event.data.insert(U"row_index", source.data.get_property<uint64_t>(U"row_index"));
            on_row_double_click.call(*this, event);
        });

        on_column_width_changed.add([this](control_base &, event_data_t &event)
        {
            uint64_t index = event.data.get_property<uint64_t>(U"column_index");

            if(index < static_cast<uint64_t>(column_list.size()))
            {
                column_list[static_cast<size_t>(index)].width = event.data.get_property<uint64_t>(U"width");
            }
        });
    }

    const vector<listview_column_t> &listview::get_listview_column_list() const
    {
        return column_list;
    }

    void listview::set_column_list(vector<listview_column_t> value)
    {
        auto retained_owner = get_retained_owner();
        vector<grid_column_t> column;
        uint64_t total = 0u;

        for(const auto &item : value)
        {
            REQUIRE((item.width > 0u) && (item.width <= (static_cast<uint64_t>(numeric_limits<int64_t>::max()) - total)), error_key_t::positive_rect_required);
            total += item.width;
            column.push_back({item.text, item.width, false});
        }

        column_list = move(value);
        grid::set_column_list(move(column));
    }

    const vector<listview_row_t> &listview::get_row_list() const
    {
        return row_list;
    }

    void listview::set_row_list(vector<listview_row_t> value)
    {
        auto retained_owner = get_retained_owner();
        bool multi = get_multi_select();
        bool keep_position = multi && (value.size() >= row_list.size());

        if(keep_position)
        {
            keep_position = equal(row_list.begin(), row_list.end(), value.begin(), [](const listview_row_t &previous, const listview_row_t &current)
            {
                return previous.id == current.id;
            });
        }

        auto previous_row_list = move(row_list);
        row_list = move(value);

        if(keep_position)
        {
            set_row_count(static_cast<uint64_t>(row_list.size()));
        }
        else
        {
            unordered_map<uint64_t, uint64_t> row_index_map;
            row_index_map.reserve(row_list.size());

            for(size_t index = 0u;index < row_list.size();index++)
            {
                if(row_list[index].id != 0u)
                {
                    row_index_map.try_emplace(row_list[index].id, static_cast<uint64_t>(index));
                }
            }

            remap_row_selection(static_cast<uint64_t>(row_list.size()), [&](uint64_t previous_index) -> optional<uint64_t>
            {
                if(previous_index >= static_cast<uint64_t>(previous_row_list.size()))
                {
                    return {};
                }

                uint64_t id = previous_row_list[static_cast<size_t>(previous_index)].id;

                if(id == 0u)
                {
                    return (previous_index < static_cast<uint64_t>(row_list.size())) ? optional<uint64_t>{previous_index} : optional<uint64_t>{};
                }

                auto found = row_index_map.find(id);
                return (found == row_index_map.end()) ? optional<uint64_t>{} : optional<uint64_t>{found->second};
            });
        }

        refresh_data();
        event_data_t event{*this, {}, U"row_list_changed"};
        on_row_list_changed.call(*this, event);
    }

    shared_ptr<const drawing_image> listview::get_row_icon(uint64_t row) const
    {
        return row_list[static_cast<size_t>(row)].icon;
    }
}