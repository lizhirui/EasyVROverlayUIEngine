#include "inputbox_window.h"
#include "common/keyboard_key.h"
#include "common/text_encoding.h"
#include "control/button.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/textbox.h"
#include "localization/language_pack.h"
#include <cstdint>
#include <memory>
#include <string>

namespace easyvrui
{
    using namespace std;

    void inputbox_window::button_ok_click()
    {
        accepted = true;

        if(!complete(dialog_result_t::ok))
        {
            accepted = false;
        }
    }

    void inputbox_window::button_cancel_click()
    {
        close();
    }

    void inputbox_window::value_textbox_key_down(key_event_args_t &event)
    {
        const auto &key = event.key;

        if(parse_keyboard_key(key) == keyboard_key_t::enter)
        {
            button_ok_click();
        }
        else if(key == U"Escape")
        {
            button_cancel_click();
        }
    }

    inputbox_window::inputbox_window(const u32string &name) : dialog_window(name)
    {
        set_title(language_pack::get_current().get_text(U"dialog_input"));
        set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
        prompt_label = make_shared<label>(U"label_prompt");
        prompt_label->set_rect(rectangle_t{CONTENT_MARGIN, PROMPT_TOP, WINDOW_WIDTH - (CONTENT_MARGIN * 2u), PROMPT_HEIGHT});
        get_control_list().add(prompt_label);
        value_textbox = make_shared<textbox>(U"textbox_value");
        value_textbox->set_rect(rectangle_t{CONTENT_MARGIN, INPUT_TOP, WINDOW_WIDTH - (CONTENT_MARGIN * 2u), INPUT_HEIGHT});
        get_control_list().add(value_textbox);
        button_ok = make_shared<button>(U"button_ok");
        button_ok->set_rect(rectangle_t{ACTION_LEFT, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
        button_ok->set_text(language_pack::get_current().get_text(U"dialog_ok"));
        get_control_list().add(button_ok);
        button_cancel = make_shared<button>(U"button_cancel");
        button_cancel->set_rect(rectangle_t{(ACTION_LEFT + ACTION_WIDTH) + ACTION_GAP, ACTION_TOP, ACTION_WIDTH, ACTION_HEIGHT});
        button_cancel->set_text(language_pack::get_current().get_text(U"dialog_cancel"));
        get_control_list().add(button_cancel);

        on_shown += [this](control_base &, event_args_t &)
        {
            value_textbox->select(0u, static_cast<uint64_t>(value_textbox->get_text().size()));
            value_textbox->focus();
        };

        value_textbox->on_key_down += [this](control_base &, key_event_args_t &event)
        {
            value_textbox_key_down(event);
        };

        button_ok->on_click += [this](control_base &, event_args_t &)
        {
            button_ok_click();
        };

        button_cancel->on_click += [this](control_base &, event_args_t &)
        {
            button_cancel_click();
        };
    }

    inputbox_window::~inputbox_window()
    {
        on_shown.clear();
        value_textbox->on_key_down.clear();
        button_ok->on_click.clear();
        button_cancel->on_click.clear();
    }

    const u32string &inputbox_window::get_prompt() const
    {
        return prompt_label->get_text();
    }

    void inputbox_window::set_prompt(const u32string &value)
    {
        prompt_label->set_text(value);
    }

    const u32string &inputbox_window::get_text() const
    {
        return value_textbox->get_text();
    }

    bool inputbox_window::get_accepted() const
    {
        return accepted;
    }

    void inputbox_window::set_text(const u32string &value)
    {
        value_textbox->set_text(value);
    }

    uint64_t inputbox_window::get_max_length() const
    {
        return value_textbox->get_max_length();
    }

    void inputbox_window::set_max_length(uint64_t value)
    {
        value_textbox->set_max_length(value);
    }
}