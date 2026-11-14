#include "designer_table_dialog.h"
#include "easyvr/control/button.h"
#include "easyvr/control/label.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvr;

void designer_table_dialog::refresh_table()
{
    grid_content->set_data_provider(static_cast<uint64_t>(row_list.size()), [this](uint64_t row, uint64_t column)
    {
        return row_list.at(static_cast<size_t>(row)).at(static_cast<size_t>(column));
    },

    [this](uint64_t row, uint64_t column, const grid_value_t &value, u32string &)
    {
        row_list.at(static_cast<size_t>(row)).at(static_cast<size_t>(column)) = value;
        return true;
    });
}

void designer_table_dialog::execute_action(const u32string &action)
{
    if(action == U"cancel")
    {
        grid_content->cancel_edit();
        close();
        return;
    }

    if(grid_content->get_editing() && !grid_content->commit_edit())
    {
        return;
    }

    int64_t selected = grid_content->get_selected_index();

    if(action == U"confirm")
    {
        u32string error;

        if(writer && !writer(row_list, error))
        {
            label_error->set_text(error);
            return;
        }

        close("ok");
        return;
    }

    if(action == U"add")
    {
        row_list.emplace_back(column_list.size(), u32string{});
        selected = static_cast<int64_t>(row_list.size()) - int64_t{1};
    }
    else if((selected >= 0) && (static_cast<size_t>(selected) < row_list.size()))
    {
        size_t index = static_cast<size_t>(selected);

        if(action == U"remove")
        {
            row_list.erase(row_list.begin() + static_cast<ptrdiff_t>(index));
            selected = min(selected, static_cast<int64_t>(row_list.size()) - int64_t{1});
        }
        else if((action == U"up") && (index > 0u))
        {
            swap(row_list[index], row_list[index - size_t{1u}]);
            selected--;
        }
        else if((action == U"down") && ((index + size_t{1u}) < row_list.size()))
        {
            swap(row_list[index], row_list[index + size_t{1u}]);
            selected++;
        }
    }

    refresh_table();
    grid_content->set_selected_index(selected);
}

void designer_table_dialog::create_action(const u32string &action, uint64_t index)
{
    auto button_action = make_shared<button>(U"button_" + action);
    button_action->set_text(language.get_text(action));
    button_action->set_rect(rectangle_t{MARGIN + (index * (ACTION_WIDTH + ACTION_GAP)), ACTION_TOP, ACTION_WIDTH, 42u});

    button_action->on_click += [this, action](control_base &, event_data_t &)
    {
        execute_action(action);
    };

    get_control_list().add(button_action);
}

designer_table_dialog::designer_table_dialog(const u32string &name) : window(name)
{
    set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
    grid_content = make_shared<grid>(U"grid_content");
    grid_content->set_rect(rectangle_t{MARGIN, TABLE_TOP, WINDOW_WIDTH - (MARGIN * uint64_t{2u}), TABLE_HEIGHT});
    grid_content->set_selection_mode(grid_selection_mode_t::row);
    get_control_list().add(grid_content);
    label_error = make_shared<label>(U"label_error");
    label_error->set_rect(rectangle_t{MARGIN, 620u, WINDOW_WIDTH - (MARGIN * uint64_t{2u}), 36u});
    get_control_list().add(label_error);
    create_action(U"add", 0u);
    create_action(U"remove", 1u);
    create_action(U"up", 2u);
    create_action(U"down", 3u);
    create_action(U"confirm", 4u);
    create_action(U"cancel", 5u);
}

designer_table_dialog::~designer_table_dialog() = default;

void designer_table_dialog::set_source(vector<grid_column_t> column, vector<vector<grid_value_t>> row, function<bool(const vector<vector<grid_value_t>> &, u32string &)> callback)
{
    column_list = move(column);
    row_list = move(row);
    writer = move(callback);
    grid_content->set_column_list(column_list);
    refresh_table();
}

const vector<vector<grid_value_t>> &designer_table_dialog::get_row_list() const
{
    return row_list;
}