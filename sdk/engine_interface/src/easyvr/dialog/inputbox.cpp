#include "inputbox.h"
#include "common/text_encoding.h"
#include "control/button.h"
#include "control/control_collection.h"
#include "control/label.h"
#include "control/textbox.h"
#include "localization/language_pack.h"
#include <cstdint>
#include <memory>
#include <string>

namespace easyvr
{
    using namespace std;

    void inputbox::button_ok_click()
    {
        accepted = true;

        if(!close(convert_u32str_to_str(value_textbox->get_text())))
        {
            accepted = false;
        }
    }

    void inputbox::button_cancel_click()
    {
        close();
    }

    void inputbox::value_textbox_key_down(event_data_t &event)
    {
        const auto &key = event.data.get_property<u32string>(U"key");

        if(key == U"Enter")
        {
            button_ok_click();
        }
        else if(key == U"Escape")
        {
            button_cancel_click();
        }
    }

    inputbox::inputbox(const u32string &name) : dialog_window(name)
    {
        set_title(language_pack::get_current().get_text(U"dialog_input"));
        set_rect(rectangle_t{0u, 0u, WINDOW_WIDTH, WINDOW_HEIGHT});
        prompt_label = make_shared<label>(U"prompt");
        prompt_label->set_rect(rectangle_t{CONTENT_MARGIN, PROMPT_TOP, WINDOW_WIDTH - (CONTENT_MARGIN * 2u), PROMPT_HEIGHT});
        get_control_list().add(prompt_label);
        value_textbox = make_shared<textbox>(U"value");
        value_textbox->set_rect(rectangle_t{CONTENT_MARGIN, INPUT_TOP, WINDOW_WIDTH - (CONTENT_MARGIN * 2u), INPUT_HEIGHT});
        get_control_list().add(value_textbox);
        button_ok = make_shared<button>(U"button_ok");
        button_ok->set_rect(rectangle_t{(((WINDOW_WIDTH - CONTENT_MARGIN) - CANCEL_WIDTH) - ACTION_GAP) - OK_WIDTH, ACTION_TOP, OK_WIDTH, ACTION_HEIGHT});
        button_ok->set_text(language_pack::get_current().get_text(U"dialog_ok"));
        get_control_list().add(button_ok);
        button_cancel = make_shared<button>(U"button_cancel");
        button_cancel->set_rect(rectangle_t{(WINDOW_WIDTH - CONTENT_MARGIN) - CANCEL_WIDTH, ACTION_TOP, CANCEL_WIDTH, ACTION_HEIGHT});
        button_cancel->set_text(language_pack::get_current().get_text(U"dialog_cancel"));
        get_control_list().add(button_cancel);

        value_textbox->on_key_down += [this](control_base &, event_data_t &event)
        {
            value_textbox_key_down(event);
        };

        button_ok->on_click += [this](control_base &, event_data_t &)
        {
            button_ok_click();
        };

        button_cancel->on_click += [this](control_base &, event_data_t &)
        {
            button_cancel_click();
        };
    }

    inputbox::~inputbox()
    {
        value_textbox->on_key_down.clear();
        button_ok->on_click.clear();
        button_cancel->on_click.clear();
    }

    const u32string &inputbox::get_prompt() const
    {
        return prompt_label->get_text();
    }

    void inputbox::set_prompt(const u32string &value)
    {
        prompt_label->set_text(value);
    }

    const u32string &inputbox::get_text() const
    {
        return value_textbox->get_text();
    }

    bool inputbox::get_accepted() const
    {
        return accepted;
    }

    void inputbox::set_text(const u32string &value)
    {
        value_textbox->set_text(value);
    }

    uint64_t inputbox::get_max_length() const
    {
        return value_textbox->get_max_length();
    }

    void inputbox::set_max_length(uint64_t value)
    {
        value_textbox->set_max_length(value);
    }

    shared_ptr<inputbox> inputbox::show(window &owner, const u32string &prompt, const u32string &title, const u32string &initial_text)
    {
        auto dialog = make_shared<inputbox>(U"inputbox");
        dialog->set_prompt(prompt);

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        dialog->set_text(initial_text);
        dialog->show_dialog(owner);
        return dialog;
    }
}