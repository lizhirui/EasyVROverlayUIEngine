#include "translator_window.h"
#include <cmath>
#include "application_support.h"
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
    auto &collection = tab.get_page_list()[U"tabpage_custom"].get_control_list();
    auto &placeholder = collection[name];
    size_t index = collection.get_index(placeholder);
    item->set_rect(placeholder.get_rect());
    collection.insert(index, item);
    auto removed = collection.remove(placeholder);
    removed->dispose();
}

void translator_window::listview_column_click(listview_column_event_args_t &event)
{
    uint64_t column = event.index;

    if(column >= listview_sample->get_column_list().get_size())
    {
        return;
    }

    sort_ascending = (sorted_column == static_cast<int64_t>(column)) ? !sort_ascending : true;
    sorted_column = static_cast<int64_t>(column);
    auto &collection = listview_sample->get_item_list();
    vector<shared_ptr<listview_item>> item_list;
    item_list.reserve(collection.get_size());

    for(size_t index = 0u;index < collection.get_size();index++)
    {
        item_list.push_back(collection[index]);
    }

    stable_sort(item_list.begin(), item_list.end(), [column, this](const shared_ptr<listview_item> &left, const shared_ptr<listview_item> &right)
    {
        const auto &left_text = left->get_cell_list()[static_cast<size_t>(column)];
        const auto &right_text = right->get_cell_list()[static_cast<size_t>(column)];
        return sort_ascending ? (left_text < right_text) : (right_text < left_text);
    });

    collection.assign(move(item_list));
}

void translator_window::grid_edit_changed(grid_cell_event_args_t &event)
{
    bool failed = !event.error.empty();
    label_grid_status->set_text(failed ? grid_sample->get_edit_error() : u32string{});
    label_grid_status->set_visible(failed);
}

void translator_window::open_font_dialog()
{
    auto dialog_owner = dynamic_pointer_cast<window>(shared_from_this());
    auto caption = label_caption;
    auto selected = font_dialog(caption->get_font(), {}, font_t{}, dialog_owner.get());

    if((selected && !dialog_owner->get_closed()) && !caption->get_disposed())
    {
        caption->set_font(*selected);
    }
}

void translator_window::menu_item_click(control_base &source)
{
    const auto &name = source.get_name();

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
        tab.set_selected_index(static_cast<int64_t>(tab.get_page_list().get_index(tab.get_page_list()[U"tabpage_grid"])));
    }
    else
    {
        bool checked = dynamic_cast<menuitem &>(source).get_checked();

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

void translator_window::combobox_frame_selection_changed(event_args_t &)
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
        reparent(FRAME_ORDER[static_cast<size_t>(selected_index)], true);
        label_error->set_visible(false);
    }
    catch(const engine_error &error)
    {
        label_error->set_text(get_user_error_message(error));
        label_error->set_visible(true);
        auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), get_reference_object());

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

    slider_control->on_value_changed += [progress_control, slider_source](control_base &, event_args_t &)
    {
        if(auto item = slider_source.lock(); item && !item->get_disposed())
        {
            progress_control->set_value(item->get_value());
        }
    };

    treeview_view->get_node_list()[0u]->expand();

    listview_sample->on_column_click += [this](control_base &, listview_column_event_args_t &event)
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
        *signal += [this](control_base &, grid_cell_event_args_t &event)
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
        item->on_click += [this](control_base &source, event_args_t &)
        {
            menu_item_click(source);
        };
    }

    combobox_frame->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        combobox_frame_selection_changed(event);
    };

    const auto INITIAL = get_rect();
    vector<pair<control *, rectangle_t>> initial_control_list;

    for(auto *item : get_control_list().get_item_list())
    {
        if(item->get_type() != U"menubar")
        {
            initial_control_list.emplace_back(item, item->get_rect());
        }
    }

    on_size_changed += [this, INITIAL, initial_control_list = move(initial_control_list)](control_base &, event_args_t &)
    {
        const auto CURRENT = get_rect();
        const double HORIZONTAL_SCALE = static_cast<double>(CURRENT.width) / static_cast<double>(INITIAL.width);
        const double VERTICAL_SCALE = static_cast<double>(CURRENT.height) / static_cast<double>(INITIAL.height);

        auto horizontal = [HORIZONTAL_SCALE](uint64_t edge)
        {
            return static_cast<uint64_t>(round(static_cast<double>(edge) * HORIZONTAL_SCALE));
        };

        auto vertical = [VERTICAL_SCALE](uint64_t edge)
        {
            return static_cast<uint64_t>(round(static_cast<double>(edge) * VERTICAL_SCALE));
        };

        for(const auto &[item, source] : initial_control_list)
        {
            uint64_t left = horizontal(source.left);
            uint64_t top = vertical(source.top);
            item->set_rect({left, top, horizontal(source.left + source.width) - left, vertical(source.top + source.height) - top});
        }
    };
}

translator_window::~translator_window()
{
    on_size_changed.clear();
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

void translator_window::select_reference_object(reference_object_t reference)
{
    auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), reference);
    combobox_frame->set_selected_index((iterator == FRAME_ORDER.end()) ? int64_t{0} : static_cast<int64_t>(distance(FRAME_ORDER.begin(), iterator)));
    set_reference_object(reference);
}

button &translator_window::get_screen_viewer_button() const
{
    return *button_screen_viewer;
}