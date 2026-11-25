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

    void show_messagebox(const u32string &message, const u32string &title, messagebox_icon_t icon, window &owner)
    {
        if((message.empty() || owner.get_closed()) || owner.get_disposed())
        {
            return;
        }

        if(!owner.get_visible())
        {
            auto subscription = make_shared<uint64_t>();

            *subscription = owner.on_shown.add([message, title, icon, subscription](control_base &source, event_args_t &)
            {
                auto &target = static_cast<window &>(source);
                target.on_shown.remove(*subscription);

                target.begin_invoke([&target, message, title, icon]()
                {
                    show_messagebox(message, title, icon, target);
                });
            });

            return;
        }

        dialog_context::show_message(message, title, icon, owner);
    }

    dialog_result_t messagebox(const u32string &message, const u32string &title, messagebox_button_set_t button_set, messagebox_icon_t icon, dialog_result_t default_button, window *owner)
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

        dialog->on_shown += [weak_dialog, default_button](control_base &, event_args_t &)
        {
            if(auto current = weak_dialog.lock())
            {
                current->set_default_button(default_button);
            }
        };

        return dialog_context::wait(dialog, owner);
    }

    u32string messagebox(const u32string &message, const u32string &title, const vector<messagebox_button_t> &button_list, messagebox_icon_t icon, const u32string &default_button_name, window *owner)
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

        dialog->on_shown += [weak_dialog, default_button_name](control_base &, event_args_t &)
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