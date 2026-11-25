#include "designer_table_dialog.h"
#include "designer_dialog_layout.h"
#include "application_support.h"
#include <easyvrui.h>
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

using namespace std;
using namespace easyvrui;

class designer_table_dialog::content_grid : public grid
{
    protected:
        void process_input(control_input_event_args_t &event) override
        {
            if((event.type == control_input_type_t::focus_out) && get_editing())
            {
                commit_edit();
            }

            grid::process_input(event);
        }

    public:
        explicit content_grid(const u32string &name) : grid(name)
        {
        }
};

bool designer_table_dialog::validate_cell(grid_cell_t cell, const grid_value_t &value, u32string &error) const
{
    if(find(positive_integer_column_list.begin(), positive_integer_column_list.end(), cell.column) == positive_integer_column_list.end())
    {
        return true;
    }

    if(const auto *number = get_if<int64_t>(&value))
    {
        if(*number > int64_t{0})
        {
            return true;
        }
    }
    else if(const auto *text = get_if<u32string>(&value))
    {
        string encoded = form_designer_support::convert_u32str_to_str(*text);
        uint64_t positive_value = 0u;
        auto parsed = from_chars(encoded.data(), encoded.data() + encoded.size(), positive_value);

        if(((parsed.ec == errc{}) && (parsed.ptr == (encoded.data() + encoded.size()))) && ((positive_value > 0u) && (positive_value <= static_cast<uint64_t>(numeric_limits<int64_t>::max()))))
        {
            return true;
        }
    }

    error = language.get_text(U"designer_column_width");
    return false;
}

void designer_table_dialog::show_edit_error(const u32string &error)
{
    if(edit_error_pending)
    {
        return;
    }

    edit_error_pending = true;
    weak_ptr<control_base> lifetime = weak_from_this();

    begin_invoke([lifetime, error]()
    {
        auto dialog = dynamic_pointer_cast<designer_table_dialog>(lifetime.lock());

        if(!dialog || dialog->get_disposed())
        {
            return;
        }

        dialog->edit_error_pending = false;

        if(!dialog->get_visible())
        {
            return;
        }

        if(!dialog->grid_content->get_edit_error().empty())
        {
            dialog->grid_content->cancel_edit();
        }

        messagebox(error, dialog->language.get_text(U"edit_collection"), messagebox_button_set_t::ok, messagebox_icon_t::error, dialog_result_t::none, dialog.get());
    });
}

void designer_table_dialog::refresh_table()
{
    grid_content->set_data_provider(static_cast<uint64_t>(row_list.size()), [this, token = weak_ptr<uint8_t>(callback_lifetime)](uint64_t row, uint64_t column)
    {
        if(token.expired())
        {
            return grid_value_t{u32string{}};
        }

        return row_list.at(static_cast<size_t>(row)).at(static_cast<size_t>(column));
    },

    [this, token = weak_ptr<uint8_t>(callback_lifetime)](uint64_t row, uint64_t column, const grid_value_t &value, u32string &error)
    {
        if(token.expired())
        {
            return false;
        }

        if(!validate_cell(grid_cell_t{row, column}, value, error))
        {
            return false;
        }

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

    if(edit_error_pending || (grid_content->get_editing() && !grid_content->commit_edit()))
    {
        return;
    }

    int64_t selected = grid_content->get_selected_index();

    if(action == U"confirm")
    {
        u32string error;

        if(writer && !writer(row_list, error))
        {
            show_messagebox(error, language.get_text(U"error"), messagebox_icon_t::error, *this);
            return;
        }

        set_dialog_result(easyvrui::dialog_result_t::ok);
        return;
    }

    if(action == U"add")
    {
        row_list.emplace_back(column_list.size(), u32string{});

        for(uint64_t column : positive_integer_column_list)
        {
            row_list.back().at(static_cast<size_t>(column)) = static_cast<int64_t>(grid_column_t::DEFAULT_WIDTH);
        }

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

void designer_table_dialog::bind_action(const u32string &action)
{
    auto button_action = dynamic_pointer_cast<button>(get_control_list()[U"button_" + action].shared_from_this());
    button_action->set_text(language.get_text(action));

    button_action->on_click += [this, action](control_base &, event_args_t &)
    {
        execute_action(action);
    };
}

designer_table_dialog::designer_table_dialog(const u32string &name) : designer_table_dialog_ui(name)
{
    grid_content = make_shared<content_grid>(U"grid_content");
    grid_content->set_rect(blank_grid_content->get_rect());
    grid_content->set_selection_mode(grid_selection_mode_t::row);
    size_t index = get_control_list().get_index(*blank_grid_content);
    auto placeholder = get_control_list().remove(*blank_grid_content);
    placeholder->dispose();
    get_control_list().insert(index, grid_content);

    grid_content->set_edit_validator([this, token = weak_ptr<uint8_t>(callback_lifetime)](grid_cell_t cell, const grid_value_t &value, u32string &error)
    {
        return !token.expired() && validate_cell(cell, value, error);
    });

    grid_content->on_edit_failed += [this](control_base &, grid_cell_event_args_t &event)
    {
        show_edit_error(event.error);
    };

    bind_action(U"add");
    bind_action(U"remove");
    bind_action(U"up");
    bind_action(U"down");
    bind_action(U"confirm");
    bind_action(U"cancel");
    bind_designer_dialog_layout(*this, std::array{button_add.get(), button_remove.get(), button_up.get(), button_down.get(), button_confirm.get(), button_cancel.get()}, 16u);
}

designer_table_dialog::~designer_table_dialog()
{
    on_size_changed.clear();
    callback_lifetime.reset();
    grid_content->on_edit_failed.clear();

    for(const auto &action : {button_add, button_remove, button_up, button_down, button_confirm, button_cancel})
    {
        action->on_click.clear();
    }
}

void designer_table_dialog::set_source(vector<grid_column_t> column, vector<vector<grid_value_t>> row, function<bool(const vector<vector<grid_value_t>> &, u32string &)> callback)
{
    positive_integer_column_list.clear();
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

void designer_table_dialog::set_positive_integer_column_list(vector<uint64_t> value)
{
    for(uint64_t column : value)
    {
        FORM_DESIGNER_REQUIRE(column < static_cast<uint64_t>(column_list.size()), error_key_t::grid_cell_type_mismatch);
    }

    positive_integer_column_list = move(value);
}