#include "translator_window.h"
#include "toolbar_demo_page.h"
#include "drawing_control.h"
#include "drawing_image.h"
#include "meter_control.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/button.h"
#include "easyvr/control/checkbox.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/image.h"
#include "easyvr/control/listview.h"
#include "easyvr/control/menuitem.h"
#include "easyvr/localization/language_pack.h"
#include "easyvr/control/numericupdown.h"
#include "easyvr/control/panel.h"
#include "easyvr/control/progressbar.h"
#include "easyvr/control/radiobutton.h"
#include "easyvr/control/scrollpanel.h"
#include "easyvr/control/slider.h"
#include "easyvr/control/splitter.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/tabpage_collection.h"
#include "easyvr/control/textbox.h"
#include "easyvr/control/treeview.h"
#include "easyvr/dialog/font_dialog.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace std;
using namespace easyvr;

u32string translator_window::create_multiline_sample() const
{
    u32string text;

    for(uint64_t index = 1u;index <= SAMPLE_LINE_COUNT;index++)
    {
        if(!text.empty())
        {
            text += U'\n';
        }

        text += U"Line ";

        if(index < TWO_DIGIT_BOUNDARY)
        {
            text += U'0';
        }

        text += convert_str_to_u32str(to_string(index));
        text += U" | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.";
    }

    return text;
}

shared_ptr<tabpage> translator_window::create_text_page()
{
    auto page_text = make_shared<tabpage>(U"page_text");
    auto textbox_unicode = make_shared<textbox>(U"textbox_unicode");
    textbox_unicode->set_rect(UNICODE_RECTANGLE);
    textbox_unicode->set_text(U"Graphemes: e\u0301 / \U0001f469\u200d\U0001f4bb");
    textbox_unicode->set_max_length(UNICODE_MAXIMUM_LENGTH);
    page_text->get_control_list().add(textbox_unicode);
    auto combobox_editable = make_shared<combobox>(U"combobox_editable");
    combobox_editable->set_rect(EDITABLE_RECTANGLE);
    combobox_editable->set_editable(true);
    combobox_editable->set_item_list({U"English", U"\u4e2d\u6587", U"\u65e5\u672c\u8a9e"});
    combobox_editable->set_text(U"Type a native value");
    page_text->get_control_list().add(combobox_editable);
    return page_text;
}

shared_ptr<tabpage> translator_window::create_custom_page()
{
    auto page_custom = make_shared<tabpage>(U"page_custom");
    auto meter_local = make_shared<meter_control>(U"meter_local");
    meter_local->set_rect(METER_RECTANGLE);
    page_custom->get_control_list().add(meter_local);
    auto drawing_local = make_shared<drawing_control>(U"drawing_local");
    drawing_local->set_rect(DRAWING_RECTANGLE);
    page_custom->get_control_list().add(drawing_local);
    return page_custom;
}

shared_ptr<tabpage> translator_window::create_scrolling_page()
{
    auto page_scrolling = make_shared<tabpage>(U"page_scrolling");
    auto label_scrolling = make_shared<label>(U"label_scrolling");
    label_scrolling->set_rect(SCROLL_LABEL_RECTANGLE);
    label_scrolling->set_text(U"Hover text or list, then move that hand's stick up / down.");
    page_scrolling->get_control_list().add(label_scrolling);
    auto textbox_multiline = make_shared<textbox>(U"textbox_multiline");
    textbox_multiline->set_rect(MULTILINE_RECTANGLE);
    textbox_multiline->set_multiline(true);
    textbox_multiline->set_horizontal_scrollbar_visible(true);
    textbox_multiline->set_vertical_scrollbar_visible(true);
    textbox_multiline->set_text(create_multiline_sample());
    page_scrolling->get_control_list().add(textbox_multiline);
    return page_scrolling;
}

shared_ptr<tabpage> translator_window::create_input_page()
{
    auto page_input = make_shared<tabpage>(U"page_input");
    auto check_option = make_shared<checkbox>(U"check_option");
    check_option->set_rect(CHECKBOX_RECTANGLE);
    check_option->set_text(U"Enable option");
    page_input->get_control_list().add(check_option);
    auto radio_first = make_shared<radiobutton>(U"radio_first");
    radio_first->set_rect(RADIO_FIRST_RECTANGLE);
    radio_first->set_text(U"First choice");
    radio_first->set_checked(true);
    page_input->get_control_list().add(radio_first);
    auto radio_second = make_shared<radiobutton>(U"radio_second");
    radio_second->set_rect(RADIO_SECOND_RECTANGLE);
    radio_second->set_text(U"Second choice");
    page_input->get_control_list().add(radio_second);
    auto numeric_value = make_shared<numericupdown>(U"numeric_value");
    numeric_value->set_rect(NUMERIC_RECTANGLE);
    numeric_value->set_value(42.0);
    page_input->get_control_list().add(numeric_value);
    auto slider_value = make_shared<slider>(U"slider_value");
    slider_value->set_rect(SLIDER_RECTANGLE);
    slider_value->set_value(int64_t{65});
    page_input->get_control_list().add(slider_value);
    auto progress_value = make_shared<progressbar>(U"progress_value");
    progress_value->set_rect(PROGRESS_RECTANGLE);
    progress_value->set_value(int64_t{65});
    page_input->get_control_list().add(progress_value);
    weak_ptr<slider> slider_source = slider_value;

    slider_value->on_value_changed += [progress_value, slider_source](control_base &, event_data_t &)
    {
        if(auto item = slider_source.lock())
        {
            progress_value->set_value(item->get_value());
        }
    };

    return page_input;
}

shared_ptr<tabpage> translator_window::create_gallery_page()
{
    auto page_gallery = make_shared<tabpage>(U"page_gallery");
    auto split_view = make_shared<splitter>(U"split_view");
    split_view->set_rect(GALLERY_SPLITTER_RECTANGLE);
    auto tree_view = make_shared<treeview>(U"tree_view");
    tree_view->set_rect(GALLERY_TREE_RECTANGLE);
    tree_view->set_node_list({tree_node_t{U"project", U"Project", {tree_node_t{U"engine", U"Engine", {}}, tree_node_t{U"sdk", U"SDK", {}}}}, tree_node_t{U"app", U"Applications", {}}});
    tree_view->set_node_expanded(U"project", true);
    split_view->get_control_list().add(tree_view);
    auto image_view = make_shared<image>(U"image_view");
    image_view->set_rect(GALLERY_IMAGE_RECTANGLE);
    vector<uint8_t> pixel_data{SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL, SAMPLE_IMAGE_DARK_CHANNEL, SAMPLE_IMAGE_BRIGHT_CHANNEL};
    image_view->set_source(make_shared<drawing_image>(SAMPLE_IMAGE_WIDTH, SAMPLE_IMAGE_HEIGHT, move(pixel_data)));
    split_view->get_control_list().add(image_view);
    page_gallery->get_control_list().add(split_view);
    auto gallery_panel = make_shared<panel>(U"gallery_panel");
    gallery_panel->set_rect(GALLERY_PANEL_RECTANGLE);
    gallery_panel->set_background_color(GALLERY_PANEL_COLOR);
    auto scrolling = make_shared<scrollpanel>(U"scrolling_panel");
    scrolling->set_rect(GALLERY_SCROLL_RECTANGLE);
    auto first = make_shared<label>(U"scroll_first");
    first->set_rect(SCROLL_SAMPLE_RECTANGLE);
    first->set_text(U"Scroll this panel horizontally and vertically to inspect its clipped children.");
    scrolling->get_control_list().add(first);
    auto second = make_shared<label>(U"scroll_second");
    second->set_rect(SCROLL_SECOND_RECTANGLE);
    second->set_text(U"Second row reached by vertical scrolling.");
    scrolling->get_control_list().add(second);
    gallery_panel->get_control_list().add(scrolling);
    page_gallery->get_control_list().add(gallery_panel);
    return page_gallery;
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

shared_ptr<tabpage> translator_window::create_listview_page()
{
    auto page_listview = make_shared<tabpage>(U"page_listview");
    listview_sample = make_shared<listview>(U"listview_sample");
    listview_sample->set_rect(LISTVIEW_RECTANGLE);
    listview_sample->set_column_list({listview_column_t{U"Name", LISTVIEW_NAME_COLUMN_WIDTH}, listview_column_t{U"Type", LISTVIEW_TYPE_COLUMN_WIDTH}, listview_column_t{U"Status", LISTVIEW_STATUS_COLUMN_WIDTH}});
    listview_sample->set_row_list({listview_row_t{1u, {U"Engine", U"Core", U"Ready"}, {}}, listview_row_t{2u, {U"SDK", U"Library", U"Ready"}, {}}, listview_row_t{3u, {U"Desktop", U"App", U"Running"}, {}}, listview_row_t{4u, {U"Task Manager", U"App", U"Ready"}, {}}, listview_row_t{5u, {U"File Manager", U"App", U"Ready"}, {}}, listview_row_t{6u, {U"Pinyin IME", U"IME", U"Ready"}, {}}, listview_row_t{7u, {U"English IME", U"IME", U"Ready"}, {}}, listview_row_t{8u, {U"Japanese IME", U"IME", U"Ready"}, {}}, listview_row_t{9u, {U"US Keyboard", U"Layout", U"Ready"}, {}}, listview_row_t{10u, {U"SteamVR", U"Driver", U"Active"}, {}}, listview_row_t{11u, {U"Screen Capture", U"Driver", U"Active"}, {}}, listview_row_t{12u, {U"UI Designer", U"Tool", U"Planned"}, {}}});
    page_listview->get_control_list().add(listview_sample);

    listview_sample->on_column_click += [this](control_base &, event_data_t &event)
    {
        listview_column_click(event);
    };

    return page_listview;
}

void translator_window::populate_grid_sample()
{
    grid_sample->set_column_list({{U"Text", 160u, true}, {U"Integer", 100u, true}, {U"Float", 100u, true}, {U"Bool", 90u, true}, {U"ID (read only)", 150u, false}});
    const vector<array<grid_value_t, 5u>> ROW_LIST{{u32string{U"Locked name"}, int64_t{42}, 1.5, true, u32string{U"row-01"}}, {u32string{U"SDK"}, int64_t{-8}, 2.75, false, u32string{U"row-02"}}, {u32string{U"Desktop"}, int64_t{0}, 0.0, true, u32string{U"row-03"}}, {u32string{U"Task Manager"}, int64_t{128}, 0.25, false, u32string{U"row-04"}}, {u32string{U"File Manager"}, int64_t{256}, 0.5, true, u32string{U"row-05"}}, {u32string{U"Pinyin IME"}, int64_t{512}, 1.0, false, u32string{U"row-06"}}, {u32string{U"English IME"}, int64_t{1024}, 4.0, true, u32string{U"row-07"}}, {u32string{U"Japanese IME"}, int64_t{2048}, 8.0, false, u32string{U"row-08"}}};
    grid_sample->set_row_count(static_cast<uint64_t>(ROW_LIST.size()));

    for(size_t row = 0u;row < ROW_LIST.size();row++)
    {
        for(size_t column = 0u;column < ROW_LIST[row].size();column++)
        {
            grid_sample->set_cell_value(static_cast<uint64_t>(row), static_cast<uint64_t>(column), ROW_LIST[row][column]);
        }
    }
}

void translator_window::grid_edit_changed(event_data_t &event)
{
    bool failed = event.name == U"edit_failed";
    grid_status->set_text(failed ? grid_sample->get_edit_error() : u32string{});
    grid_status->set_visible(failed);
}

shared_ptr<tabpage> translator_window::create_grid_page()
{
    auto page_grid = make_shared<tabpage>(U"page_grid");
    grid_status = make_shared<label>(U"grid_status");
    grid_status->set_rect(LISTVIEW_STATUS_RECTANGLE);
    grid_status->set_visible(false);
    page_grid->get_control_list().add(grid_status);
    grid_sample = make_shared<grid>(U"grid_sample");
    grid_sample->set_rect(LISTVIEW_RECTANGLE);
    grid_sample->set_multi_select(true);
    populate_grid_sample();

    grid_sample->set_edit_validator([](grid_cell_t cell, const grid_value_t &, u32string &error)
    {
        if((cell.row == 0u) && (cell.column == 0u))
        {
            error = language_pack::get_current().get_text(U"grid_cell_read_only");
            return false;
        }

        return true;
    });

    page_grid->get_control_list().add(grid_sample);

    for(auto signal : {&grid_sample->on_edit_started, &grid_sample->on_edit_committed, &grid_sample->on_edit_cancelled, &grid_sample->on_edit_failed})
    {
        *signal += [this](control_base &, event_data_t &event)
        {
            grid_edit_changed(event);
        };
    }

    return page_grid;
}

void translator_window::open_font_dialog()
{
    if(dialog_font && !dialog_font->get_closed())
    {
        dialog_font->activate();
        return;
    }

    auto target = dynamic_pointer_cast<label>(get_control_list()[U"label_caption"].shared_from_this());
    auto picker = make_shared<font_dialog>(U"demo_font");
    picker->set_font(target->get_font());
    picker->set_default_font(font_t{});
    weak_ptr<font_dialog> dialog_reference = picker;
    weak_ptr<label> label_reference = target;

    picker->on_closed += [dialog_reference, label_reference](control_base &, event_data_t &)
    {
        auto selected = dialog_reference.lock();
        auto caption = label_reference.lock();

        if((selected && caption) && selected->get_accepted())
        {
            caption->set_font(selected->get_font());
        }
    };

    dialog_font = picker;
    picker->show_dialog(*this);
}

void translator_window::menu_item_click(event_data_t &event)
{
    const auto &name = event.source.get_name();

    if(name == U"menu_close")
    {
        close();
        return;
    }

    if(name == U"menu_font")
    {
        open_font_dialog();
        return;
    }

    if(name == U"menu_grid")
    {
        auto &tab = dynamic_cast<tabcontrol &>(get_control_list()[U"tab_local"]);
        tab.set_selected_index(static_cast<int64_t>(tab.tabpage_list.get_index(tab.tabpage_list[U"page_grid"])));
    }
    else
    {
        bool checked = dynamic_cast<menuitem &>(event.source).get_checked();

        if(name == U"menu_multi")
        {
            grid_sample->set_multi_select(checked);
        }
        else if(name == U"menu_row")
        {
            grid_sample->set_selection_mode(checked ? grid_selection_mode_t::row : grid_selection_mode_t::cell);
        }
    }
}

shared_ptr<menubar> translator_window::create_menu()
{
    auto bar = make_shared<menubar>(U"menu_main");
    auto file = make_shared<menuitem>(U"menu_file");
    file->set_text(U"&File");
    bar->item_list.add(file);
    auto create = make_shared<menuitem>(U"menu_new");
    create->set_text(U"&New instance");
    create->set_shortcut(U"Ctrl+N");
    file->get_submenu().add(create);
    auto settings = make_shared<menuitem>(U"menu_settings");
    settings->set_text(U"&Open settings...");
    settings->set_shortcut(U"Ctrl+O");
    file->get_submenu().add(settings);
    auto screen_viewer = make_shared<menuitem>(U"menu_screen");
    screen_viewer->set_text(U"Open &screen viewer");
    screen_viewer->set_shortcut(U"Ctrl+Shift+S");
    file->get_submenu().add(screen_viewer);
    auto separator = make_shared<menuitem>(U"menu_file_separator");
    separator->set_separator(true);
    file->get_submenu().add(separator);
    auto close_item = make_shared<menuitem>(U"menu_close");
    close_item->set_text(U"&Close");
    close_item->set_shortcut(U"Ctrl+W");
    file->get_submenu().add(close_item);
    auto view = make_shared<menuitem>(U"menu_view");
    view->set_text(U"&View");
    bar->item_list.add(view);
    auto show_grid = make_shared<menuitem>(U"menu_grid");
    show_grid->set_text(U"&Grid");
    show_grid->set_shortcut(U"Ctrl+G");
    view->get_submenu().add(show_grid);
    auto selection = make_shared<menuitem>(U"menu_selection");
    selection->set_text(U"&Selection");
    view->get_submenu().add(selection);
    auto multi = make_shared<menuitem>(U"menu_multi");
    multi->set_text(U"&Multiple cells");
    multi->set_checkable(true);
    multi->set_checked(true);
    selection->get_submenu().add(multi);
    auto row = make_shared<menuitem>(U"menu_row");
    row->set_text(U"&Whole rows");
    row->set_checkable(true);
    selection->get_submenu().add(row);
    auto tools = make_shared<menuitem>(U"menu_tools");
    tools->set_text(U"&Tools");
    bar->item_list.add(tools);
    auto choose_font = make_shared<menuitem>(U"menu_font");
    choose_font->set_text(U"&Font...");
    tools->get_submenu().add(choose_font);

    for(const auto &item : {close_item, show_grid, multi, row, choose_font})
    {
        item->on_click += [this](control_base &, event_data_t &event)
        {
            menu_item_click(event);
        };
    }

    return bar;
}

shared_ptr<tabpage> translator_window::create_screen_page()
{
    auto page_screen = make_shared<tabpage>(U"page_screen");
    auto label_screen = make_shared<label>(U"label_screen");
    label_screen->set_rect(SCREEN_LABEL_RECTANGLE);
    label_screen->set_text(U"View an available display in a separate window.");
    page_screen->get_control_list().add(label_screen);
    button_screen_viewer = make_shared<button>(U"button_screen_viewer");
    button_screen_viewer->set_rect(SCREEN_BUTTON_RECTANGLE);
    button_screen_viewer->set_text(U"Open screen viewer");
    page_screen->get_control_list().add(button_screen_viewer);
    return page_screen;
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
        reparent(reference_object_t{FRAME_ORDER[static_cast<size_t>(selected_index)], 0u}, true);
        error_label->set_visible(false);
    }
    catch(const engine_error &error)
    {
        error_label->set_text(convert_str_to_u32str(error.what()));
        error_label->set_visible(true);
        auto iterator = find(FRAME_ORDER.begin(), FRAME_ORDER.end(), get_reference_object().type);

        if(iterator != FRAME_ORDER.end())
        {
            combobox_frame->set_selected_index(static_cast<int64_t>(distance(FRAME_ORDER.begin(), iterator)));
        }
    }
}

translator_window::translator_window(const u32string &name) : window(name)
{
    set_title(U"Translator / independent instance");
    set_rect(WINDOW_RECTANGLE);
    auto label_caption = make_shared<label>(U"label_caption");
    label_caption->set_rect(CAPTION_RECTANGLE);
    label_caption->set_text(U"Live tools / multi-window experiment");
    get_control_list().add(label_caption);
    auto textbox_text = make_shared<textbox>(U"textbox_text");
    textbox_text->set_rect(TEXT_RECTANGLE);
    textbox_text->set_text(U"Hello VR");
    get_control_list().add(textbox_text);
    auto label_frame = make_shared<label>(U"label_frame");
    label_frame->set_rect(FRAME_LABEL_RECTANGLE);
    label_frame->set_text(U"Reference frame");
    get_control_list().add(label_frame);
    combobox_frame = make_shared<combobox>(U"combobox_frame");
    combobox_frame->set_rect(FRAME_SELECTOR_RECTANGLE);
    combobox_frame->set_item_list({U"World", U"Left controller", U"Right controller", U"Head", U"Body"});
    get_control_list().add(combobox_frame);
    listbox_entry = make_shared<listbox>(U"listbox_entry");
    listbox_entry->set_rect(ENTRY_RECTANGLE);
    listbox_entry->set_item_list({U"Original text", U"Translation", U"Diagnostics", U"History", U"Session overview", U"Controller tracking", U"Window position", U"Window rotation", U"Reference object", U"Body calibration", U"Input routing", U"Keyboard layout", U"Input method", U"Font preview", U"Color preview", U"Drawing command", U"Frame timing", U"Connection state", U"Resource usage", U"Scroll boundary"});
    get_control_list().add(listbox_entry);
    button_dialog = make_shared<button>(U"button_dialog");
    button_dialog->set_rect(DIALOG_BUTTON_RECTANGLE);
    button_dialog->set_text(U"Open modal settings");
    get_control_list().add(button_dialog);
    button_duplicate = make_shared<button>(U"button_duplicate");
    button_duplicate->set_rect(DUPLICATE_BUTTON_RECTANGLE);
    button_duplicate->set_text(U"New instance");
    get_control_list().add(button_duplicate);
    error_label = make_shared<label>(U"label_error");
    error_label->set_rect(STATUS_RECTANGLE);
    error_label->set_visible(false);
    get_control_list().add(error_label);
    auto tab_local = make_shared<tabcontrol>(U"tab_local");
    tab_local->set_rect(TAB_RECTANGLE);
    tab_local->tabpage_list.add(create_text_page(), U"Text");
    tab_local->tabpage_list.add(create_custom_page(), U"Drawing");
    tab_local->tabpage_list.add(create_scrolling_page(), U"Multiline");
    tab_local->tabpage_list.add(create_input_page(), U"Inputs");
    tab_local->tabpage_list.add(create_gallery_page(), U"Containers");
    tab_local->tabpage_list.add(create_listview_page(), U"ListView");
    tab_local->tabpage_list.add(create_screen_page(), U"Screen");
    tab_local->tabpage_list.add(create_grid_page(), U"Grid");
    tab_local->tabpage_list.add(make_shared<toolbar_demo_page>(U"page_toolbar"), U"Tools");
    get_control_list().add(tab_local);
    set_menu(create_menu());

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
    vector<control *> pending = bar ? bar->get_child_list() : vector<control *>{};

    while(!pending.empty())
    {
        auto item = dynamic_cast<menuitem *>(pending.back());
        pending.pop_back();
        item->on_click.clear();
        auto child_list = item->get_child_list();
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