#include "configuration_window.h"
#include <vector>
#include <utility>
#include <cmath>
#include <algorithm>
#include <easyvrui.h>
#include <memory>
#include <string>

using namespace std;
using namespace easyvrui;

void configuration_window::button_ok_click(event_args_t &)
{
    set_dialog_result(easyvrui::dialog_result_t::ok);
}

void configuration_window::button_cancel_click(event_args_t &)
{
    close();
}

configuration_window::configuration_window(const u32string &name) : configuration_window_ui(name)
{
    button_ok->on_click += [this](control_base &, event_args_t &event)
    {
        button_ok_click(event);
    };

    button_cancel->on_click += [this](control_base &, event_args_t &event)
    {
        button_cancel_click(event);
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

configuration_window::~configuration_window()
{
    on_size_changed.clear();
    button_ok->on_click.clear();
    button_cancel->on_click.clear();
}