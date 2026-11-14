#include "screen_window.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace std;
using namespace easyvr;

void screen_window::update_layout()
{
    int64_t selected_index = display_selector->get_selected_index();
    uint64_t content_width = WINDOW_WIDTH - (CONTENT_MARGIN * 2u);
    uint64_t content_height = (WINDOW_HEIGHT - BODY_TOP) - BODY_BOTTOM_MARGIN;

    if((selected_index >= 0) && (static_cast<size_t>(selected_index) < screen_option_list.size()))
    {
        const auto &selected = screen_option_list[static_cast<size_t>(selected_index)];
        content_width = selected.width;
        content_height = selected.height;
    }

    uint64_t window_width = content_width + (CONTENT_MARGIN * 2u);
    uint64_t window_height = (content_height + BODY_TOP) + BODY_BOTTOM_MARGIN;
    set_size(window_width, window_height);
    display_label->set_rect(DISPLAY_LABEL_RECTANGLE);
    display_selector->set_rect(rectangle_t{SELECTOR_LEFT, DISPLAY_SELECTOR_RECTANGLE.top, (window_width - SELECTOR_LEFT) - CONTENT_MARGIN, DISPLAY_SELECTOR_RECTANGLE.height});
    error_label->set_rect(rectangle_t{CONTENT_MARGIN, STATUS_RECTANGLE.top, content_width, STATUS_RECTANGLE.height});
    screen_view->set_rect(rectangle_t{CONTENT_MARGIN, BODY_TOP, content_width, content_height});
    display_label->set_font(font_t{U"Segoe UI", DISPLAY_FONT_SIZE, false, false});
    display_selector->set_font(font_t{U"Segoe UI", SELECTOR_FONT_SIZE, false, false});
    display_selector->set_row_height(SELECTOR_ROW_HEIGHT);
    error_label->set_font(font_t{U"Segoe UI", STATUS_FONT_SIZE, false, false});
    set_title_font(font_t{U"Segoe UI", TITLE_FONT_SIZE, false, false});
}

void screen_window::update_screen_selection()
{
    int64_t selected_index = display_selector->get_selected_index();

    if((selected_index < 0) || (static_cast<size_t>(selected_index) >= screen_option_list.size()))
    {
        screen_view->set_visible(false);
        error_label->set_text(U"No available displays");
        error_label->set_visible(true);
        update_layout();
        return;
    }

    const auto &selected = screen_option_list[static_cast<size_t>(selected_index)];
    screen_view->set_screen_id(selected.id);
    screen_view->set_visible(true);
    error_label->set_text((U"Screen " + convert_str_to_u32str(to_string(selected.id + 1u))) + U": unavailable");
    error_label->set_visible(!screen_view->get_screen_available());
    update_layout();
}

void screen_window::display_selector_selection_changed(event_data_t &)
{
    update_screen_selection();
}

void screen_window::screen_view_restored(event_data_t &)
{
    error_label->set_visible(false);
}

void screen_window::screen_view_unavailable(event_data_t &)
{
    error_label->set_text((U"Screen " + convert_str_to_u32str(to_string(screen_view->get_screen_id() + 1u))) + U": unavailable");
    error_label->set_visible(true);
}

screen_window::screen_window(const u32string &name) : window(name)
{
    set_title(U"Screen viewer");
    set_size(WINDOW_WIDTH, WINDOW_HEIGHT);
    display_label = make_shared<label>(U"display_label");
    display_label->set_rect(DISPLAY_LABEL_RECTANGLE);
    display_label->set_text(U"Display");
    get_control_list().add(display_label);
    display_selector = make_shared<combobox>(U"display_selector");
    display_selector->set_rect(DISPLAY_SELECTOR_RECTANGLE);
    get_control_list().add(display_selector);
    error_label = make_shared<label>(U"screen_error");
    error_label->set_rect(STATUS_RECTANGLE);
    error_label->set_visible(false);
    get_control_list().add(error_label);
    screen_view = make_shared<screen>(U"screen_view");
    screen_view->set_background_color(SCREEN_BACKGROUND_COLOR);
    get_control_list().add(screen_view);
    screen_option_list = get_available_screen_option_list();
    vector<u32string> display_name_list;
    display_name_list.reserve(screen_option_list.size());

    for(const auto &option : screen_option_list)
    {
        display_name_list.push_back(option.name);
    }

    display_selector->set_item_list(move(display_name_list));
    display_selector->set_enabled(!screen_option_list.empty());

    display_selector->on_selection_changed += [this](control_base &, event_data_t &event)
    {
        display_selector_selection_changed(event);
    };

    screen_view->on_screen_restored += [this](control_base &, event_data_t &event)
    {
        screen_view_restored(event);
    };

    screen_view->on_screen_unavailable += [this](control_base &, event_data_t &event)
    {
        screen_view_unavailable(event);
    };

    if(!screen_option_list.empty())
    {
        display_selector->set_selected_index(0);
    }

    update_screen_selection();
}

screen_window::~screen_window()
{
    display_selector->on_selection_changed.clear();
    screen_view->on_screen_restored.clear();
    screen_view->on_screen_unavailable.clear();
}