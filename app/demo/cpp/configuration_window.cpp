#include "configuration_window.h"
#include <easyvrui.h>
#include <memory>
#include <string>

using namespace std;
using namespace easyvrui;

void configuration_window::button_ok_click(event_data_t &)
{
    close("ok");
}

void configuration_window::button_cancel_click(event_data_t &)
{
    close();
}

configuration_window::configuration_window(const u32string &name) : configuration_window_ui(name)
{
    button_ok->on_click += [this](control_base &, event_data_t &event)
    {
        button_ok_click(event);
    };

    button_cancel->on_click += [this](control_base &, event_data_t &event)
    {
        button_cancel_click(event);
    };
}

configuration_window::~configuration_window()
{
    button_ok->on_click.clear();
    button_cancel->on_click.clear();
}