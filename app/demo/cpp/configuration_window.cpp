#include "configuration_window.h"
#include "easyvr/control/button.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/label.h"
#include "easyvr/control/textbox.h"
#include <memory>
#include <string>

using namespace std;
using namespace easyvr;

void configuration_window::button_ok_click(event_data_t &)
{
    close("ok");
}

void configuration_window::button_cancel_click(event_data_t &)
{
    close();
}

configuration_window::configuration_window(const u32string &name) : window(name)
{
    set_title(U"Modal settings");
    set_rect(WINDOW_RECTANGLE);
    auto label_info = make_shared<label>(U"label_info");
    label_info->set_rect(INFO_RECTANGLE);
    label_info->set_text(U"Only the owner branch is blocked.");
    get_control_list().add(label_info);
    auto textbox_value = make_shared<textbox>(U"textbox_value");
    textbox_value->set_rect(VALUE_RECTANGLE);
    textbox_value->set_text(U"Dialog-local value");
    get_control_list().add(textbox_value);
    button_ok = make_shared<button>(U"button_ok");
    button_ok->set_rect(APPLY_RECTANGLE);
    button_ok->set_text(U"Apply");
    get_control_list().add(button_ok);
    button_cancel = make_shared<button>(U"button_cancel");
    button_cancel->set_rect(CANCEL_RECTANGLE);
    button_cancel->set_text(U"Cancel");
    get_control_list().add(button_cancel);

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