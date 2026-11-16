#include "messagebox.h"
#include "internal/messagebox_window.h"
#include "internal/dialog_context.h"
#include <magic_enum/magic_enum.hpp>
#include <memory>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    messagebox_result_t messagebox(const u32string &message, const u32string &title, messagebox_button_set_t button_set, messagebox_result_t default_button, window *owner, messagebox_icon_t icon)
    {
        auto dialog = make_shared<messagebox_window>(U"messagebox");
        dialog->set_message(message);
        dialog->set_button_set(button_set);
        dialog->set_icon(icon);
        dialog->set_default_button(default_button);

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        weak_ptr<messagebox_window> weak_dialog = dialog;

        dialog->on_shown += [weak_dialog, default_button](control_base &, event_data_t &)
        {
            if(auto current = weak_dialog.lock())
            {
                current->set_default_button(default_button);
            }
        };

        auto result = dialog_context::wait(dialog, owner);

        if(!result.is_string())
        {
            return messagebox_result_t::none;
        }

        return magic_enum::enum_cast<messagebox_result_t>(result.get_ref<const string &>()).value_or(messagebox_result_t::none);
    }

    u32string messagebox(const u32string &message, const u32string &title, const vector<messagebox_button_t> &button_list, const u32string &default_button_name, window *owner, messagebox_icon_t icon)
    {
        auto dialog = make_shared<messagebox_window>(U"messagebox");
        dialog->set_message(message);
        dialog->set_button_list(button_list);
        dialog->set_icon(icon);
        dialog->set_default_button_name(default_button_name);

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        weak_ptr<messagebox_window> weak_dialog = dialog;

        dialog->on_shown += [weak_dialog, default_button_name](control_base &, event_data_t &)
        {
            if(auto current = weak_dialog.lock())
            {
                current->set_default_button_name(default_button_name);
            }
        };

        dialog_context::wait(dialog, owner);
        return dialog->get_chosen_name();
    }
}