#include "screen_window.h"
#include "application_support.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace easyvrui;

void screen_window::update_layout()
{
    int64_t selected_index = combobox_display->get_selected_index();
    uint64_t content_width = initial_screen_rectangle.width;
    uint64_t content_height = initial_screen_rectangle.height;

    if((selected_index >= 0) && (static_cast<size_t>(selected_index) < screen_option_list.size()))
    {
        const auto &selected = screen_option_list[static_cast<size_t>(selected_index)];
        content_width = selected.width;
        content_height = selected.height;
    }

    uint64_t window_width = content_width + horizontal_decoration;
    uint64_t window_height = content_height + vertical_decoration;
    set_size(window_width, window_height);
    resize_display_area();
}

void screen_window::resize_display_area()
{
    const auto AREA = get_rect();
    uint64_t content_width = AREA.width - min(AREA.width, horizontal_decoration);
    uint64_t content_height = AREA.height - min(AREA.height, vertical_decoration);
    uint64_t selector_right = AREA.width - min(AREA.width, selector_right_margin);
    uint64_t selector_left = min(selector_right, initial_selector_rectangle.left);
    combobox_display->set_rect(rectangle_t{selector_left, initial_selector_rectangle.top, selector_right - selector_left, initial_selector_rectangle.height});
    uint64_t frame_rate_width = min(initial_frame_rate_rectangle.width, content_width / 2u);
    uint64_t status_width = content_width - frame_rate_width;
    uint64_t status_gap = initial_frame_rate_rectangle.left - (initial_status_rectangle.left + initial_status_rectangle.width);
    label_screen_error->set_rect(rectangle_t{initial_status_rectangle.left, initial_status_rectangle.top, status_width - min(status_width, status_gap), initial_status_rectangle.height});
    label_frame_rate->set_rect(rectangle_t{initial_status_rectangle.left + status_width, initial_frame_rate_rectangle.top, frame_rate_width, initial_frame_rate_rectangle.height});
    screen_view->set_rect(rectangle_t{initial_screen_rectangle.left, initial_screen_rectangle.top, content_width, content_height});
}

void screen_window::update_screen_selection()
{
    int64_t selected_index = combobox_display->get_selected_index();

    if((selected_index < 0) || (static_cast<size_t>(selected_index) >= screen_option_list.size()))
    {
        screen_view->set_visible(false);
        label_screen_error->set_text(U"No available displays");
        label_screen_error->set_visible(true);
        update_frame_rate();
        update_layout();
        return;
    }

    const auto &selected = screen_option_list[static_cast<size_t>(selected_index)];
    screen_view->set_screen_id(selected.id);
    screen_view->set_visible(true);
    label_screen_error->set_text((U"Screen " + demo_support::convert_str_to_u32str(to_string(selected.id + 1u))) + U": unavailable");
    label_screen_error->set_visible(!screen_view->get_screen_available());
    update_frame_rate();
    update_layout();
}

void screen_window::update_frame_rate()
{
    bool available = screen_view->get_visible() && screen_view->get_screen_available();
    double capture_rate = available ? screen_view->get_capture_frame_rate() : 0.0;
    double render_rate = available ? screen_view->get_render_frame_rate() : 0.0;
    label_frame_rate->set_text(demo_support::convert_str_to_u32str(format("Capture {:.1f} / Render {:.1f} FPS", capture_rate, render_rate)));
}

void screen_window::combobox_display_selection_changed(event_args_t &)
{
    update_screen_selection();
}

void screen_window::screen_view_restored(event_args_t &)
{
    label_screen_error->set_visible(false);
    update_frame_rate();
}

void screen_window::screen_view_unavailable(event_args_t &)
{
    label_screen_error->set_text((U"Screen " + demo_support::convert_str_to_u32str(to_string(screen_view->get_screen_id() + 1u))) + U": unavailable");
    label_screen_error->set_visible(true);
    update_frame_rate();
}

screen_window::screen_window(const u32string &name) : screen_window_ui(name)
{
    initial_screen_rectangle = screen_view->get_rect();
    initial_selector_rectangle = combobox_display->get_rect();
    initial_status_rectangle = label_screen_error->get_rect();
    initial_frame_rate_rectangle = label_frame_rate->get_rect();
    horizontal_decoration = get_rect().width - initial_screen_rectangle.width;
    vertical_decoration = get_rect().height - initial_screen_rectangle.height;
    selector_right_margin = get_rect().width - (initial_selector_rectangle.left + initial_selector_rectangle.width);

    on_size_changed += [this](control_base &, event_args_t &)
    {
        resize_display_area();
    };

    screen_option_list = get_available_screen_option_list();
    vector<u32string> display_name_list;
    display_name_list.reserve(screen_option_list.size());

    for(const auto &option : screen_option_list)
    {
        display_name_list.push_back(option.name);
    }

    combobox_display->get_item_list().assign(move(display_name_list));
    combobox_display->set_enabled(!screen_option_list.empty());

    combobox_display->on_selection_changed += [this](control_base &, event_args_t &event)
    {
        combobox_display_selection_changed(event);
    };

    screen_view->on_screen_restored += [this](control_base &, event_args_t &event)
    {
        screen_view_restored(event);
    };

    screen_view->on_screen_unavailable += [this](control_base &, event_args_t &event)
    {
        screen_view_unavailable(event);
    };

    auto screen_view_frame_rate_changed = [this](control_base &, event_args_t &)
    {
        update_frame_rate();
    };

    screen_view->on_capture_frame_rate_changed += screen_view_frame_rate_changed;
    screen_view->on_render_frame_rate_changed += screen_view_frame_rate_changed;

    if(!screen_option_list.empty())
    {
        combobox_display->set_selected_index(0);
    }

    update_screen_selection();
}

screen_window::~screen_window()
{
    on_size_changed.clear();
    combobox_display->on_selection_changed.clear();
    screen_view->on_screen_restored.clear();
    screen_view->on_screen_unavailable.clear();
    screen_view->on_capture_frame_rate_changed.clear();
    screen_view->on_render_frame_rate_changed.clear();
}