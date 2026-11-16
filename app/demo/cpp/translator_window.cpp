#include "translator_window.h"
#include "toolbar_demo_page.h"
#include "drawing_control.h"
#include "meter_control.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

void translator_window::replace_blank_control(const u32string &name, const shared_ptr<control> &item)
{
    auto &tab = dynamic_cast<tabcontrol &>(get_control_list()[U"tabcontrol_local"]);
    auto &collection = tab.page_list[U"tabpage_custom"].get_control_list();
    auto &placeholder = collection[name];
    size_t index = collection.get_index(placeholder);
    item->set_rect(placeholder.get_rect());
    collection.insert(index, item);
    auto removed = collection.remove(placeholder);
    removed->dispose();
}

void translator_window::listview_column_click(event_data_t &event)
{
    uint64_t column = event.data.get_property<uint64_t>(U"column_index");

    if(column >= listview_sample->get_column_list().size())
    {
        return;
    }

    sort_ascending = (sorted_column == static_cast<int64_t>(column)) ? !sort_ascending : true;
    sorted_column = static_cast<int64_t>(column);
    int64_t previous_index = listview_sample->get_selected_index();
    const auto &previous_row_list = listview_sample->get_row_list();
    optional<uint64_t> selected_id;

    if((previous_index >= 0) && (static_cast<size_t>(previous_index) < previous_row_list.size()))
    {
        selected_id = previous_row_list[static_cast<size_t>(previous_index)].id;
    }

    auto row_list = listview_sample->get_row_list();

    stable_sort(row_list.begin(), row_list.end(), [column, this](const listview_row_t &left, const listview_row_t &right)
    {
        const u32string &left_text = left.cell_list[static_cast<size_t>(column)];
        const u32string &right_text = right.cell_list[static_cast<size_t>(column)];
        return sort_ascending ? (left_text < right_text) : (right_text < left_text);
    });

    listview_sample->set_row_list(move(row_list));
    const auto &sorted_row_list = listview_sample->get_row_list();
    int64_t sorted_index = -1;

    if(selected_id)
    {
        auto selected = find_if(sorted_row_list.begin(), sorted_row_list.end(), [selected_id](const listview_row_t &item)
        {
            return item.id == (*selected_id);
        });

        if(selected != sorted_row_list.end())
        {
            sorted_index = static_cast<int64_t>(distance(sorted_row_list.begin(), selected));
        }
    }

    if(listview_sample->get_selected_index() != sorted_index)
    {
        listview_sample->set_selected_index(sorted_index);
    }
}

void translator_window::grid_edit_changed(event_data_t &event)
{
    bool failed = event.name == U"edit_failed";
    label_grid_status->set_text(failed ? grid_sample->get_edit_error() : u32string{});
    label_grid_status->set_visible(failed);
}

void translator_window::open_font_dialog()
{
    auto owner = dynamic_pointer_cast<window>(shared_from_this());
    auto caption = label_caption;
    auto selected = font_dialog(caption->get_font(), {}, owner.get(), font_t{});

    if((selected && !owner->get_closed()) && !caption->get_disposed())
    {
        caption->set_font(*selected);
    }
}

void translator_window::menu_item_click(event_data_t &event)
{
    const auto &name = event.source.get_name();

    if(name == U"menuitem_close")
    {
        close();
        return;
    }

    if(name == U"menuitem_font")
    {
        open_font_dialog();
        return;
    }

    if(name == U"menuitem_grid")
    {
        auto &tab = dynamic_cast<tabcontrol &>(get_control_list()[U"tabcontrol_local"]);
        tab.set_selected_index(static_cast<int64_t>(tab.page_list.get_index(tab.page_list[U"tabpage_grid"])));
    }
    else
    {
        bool checked = dynamic_cast<menuitem &>(event.source).get_checked();

        if(name == U"menuitem_multi")
        {
            grid_sample->set_multi_select(checked);
        }
        else if(name == U"menuitem_row")
        {
            grid_sample->set_selection_mode(checked ? grid_selection_mode_t::row : grid_selection_mode_t::cell);
        }
    }
}

void translator_window::combobox_frame_selection_changed(event_data_t &)
{
    if(!get_loaded())
    {
        return;
    }

    int64_t selected_index = combobox_frame->get_selected_index();

    if((selected_index < int64_t{0}) || (static_cast<uint64_t>(selected_index) >= static_cast<uint64_t>(FRAME_ORDER.size())))
    {
        return;
    }

    try
    {
        reparent(reference_object_t{FRAME_ORDER[static_cast<size_t>(selected_index)]}, true);
        label_error->set_visible(false);
    }
    catch(const engine_error &error)
    {
        label_error->set_text(convert_str_to_u32str(error.what()));
        label_error->set_visible(true);
        auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), get_reference_object().type);

        if(iterator != FRAME_ORDER.end())
        {
            combobox_frame->set_selected_index(static_cast<int64_t>(distance(FRAME_ORDER.begin(), iterator)));
        }
    }
}

translator_window::translator_window(const u32string &name) : translator_window_ui(name)
{
    replace_blank_control(U"blank_meter_local", make_shared<meter_control>(U"meter_local"));
    replace_blank_control(U"blank_drawing_local", make_shared<drawing_control>(U"drawing_local"));
    toolbar_behavior = make_unique<toolbar_demo_page>(tabpage_toolbar);
    auto slider_control = this->slider_value;
    auto progress_control = this->progressbar_value;
    weak_ptr<slider> slider_source = slider_control;

    slider_control->on_value_changed += [progress_control, slider_source](control_base &, event_data_t &)
    {
        if(auto item = slider_source.lock(); item && !item->get_disposed())
        {
            progress_control->set_value(item->get_value());
        }
    };

    treeview_view->set_node_expanded(U"project", true);

    listview_sample->on_column_click += [this](control_base &, event_data_t &event)
    {
        listview_column_click(event);
    };

    grid_sample->set_edit_validator([](grid_cell_t cell, const grid_value_t &, u32string &error)
    {
        if((cell.row == 0u) && (cell.column == 0u))
        {
            error = language_pack::get_current().get_text(U"grid_cell_read_only");
            return false;
        }

        return true;
    });

    for(auto signal : {&grid_sample->on_edit_started, &grid_sample->on_edit_committed, &grid_sample->on_edit_cancelled, &grid_sample->on_edit_failed})
    {
        *signal += [this](control_base &, event_data_t &event)
        {
            grid_edit_changed(event);
        };
    }

    auto &file = dynamic_cast<menuitem &>(get_menu()->get_control_list()[U"menuitem_file"]);
    auto &view = dynamic_cast<menuitem &>(get_menu()->get_control_list()[U"menuitem_view"]);
    auto &selection = dynamic_cast<menuitem &>(view.get_control_list()[U"menuitem_selection"]);
    auto &tools = dynamic_cast<menuitem &>(get_menu()->get_control_list()[U"menuitem_tools"]);

    for(control *item : {&file.get_control_list()[U"menuitem_close"], &view.get_control_list()[U"menuitem_grid"], &selection.get_control_list()[U"menuitem_multi"], &selection.get_control_list()[U"menuitem_row"], &tools.get_control_list()[U"menuitem_font"]})
    {
        item->on_click += [this](control_base &, event_data_t &event)
        {
            menu_item_click(event);
        };
    }

    combobox_frame->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        combobox_frame_selection_changed(event);
    };
}

translator_window::~translator_window()
{
    combobox_frame->on_selection_changed.clear();
    listbox_entry->on_selection_changed.clear();
    listview_sample->on_column_click.clear();
    listview_sample->on_selection_changed.clear();
    listview_sample->on_row_double_click.clear();
    grid_sample->on_edit_started.clear();
    grid_sample->on_edit_committed.clear();
    grid_sample->on_edit_cancelled.clear();
    grid_sample->on_edit_failed.clear();
    grid_sample->set_edit_validator({});
    auto bar = get_menu();
    vector<control *> pending = bar ? bar->get_control_list().get_item_list() : vector<control *>{};

    while(!pending.empty())
    {
        auto item = dynamic_cast<menuitem *>(pending.back());
        pending.pop_back();
        item->on_click.clear();
        auto child_list = item->get_control_list().get_item_list();
        pending.insert(pending.end(), child_list.begin(), child_list.end());
    }

    button_screen_viewer->on_click.clear();
    button_dialog->on_click.clear();
    button_duplicate->on_click.clear();
}

void translator_window::select_reference_object(const reference_object_t &reference)
{
    auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), reference.type);
    combobox_frame->set_selected_index((iterator == FRAME_ORDER.end()) ? int64_t{0} : static_cast<int64_t>(distance(FRAME_ORDER.begin(), iterator)));
    set_reference_object(reference);
}

button &translator_window::get_screen_viewer_button() const
{
    return *button_screen_viewer;
}