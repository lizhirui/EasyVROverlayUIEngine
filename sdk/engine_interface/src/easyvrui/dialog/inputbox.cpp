#include "inputbox.h"
#include "internal/inputbox_window.h"
#include "internal/dialog_context.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace easyvrui
{
    using namespace std;

    optional<u32string> inputbox(const u32string &prompt, const u32string &title, const u32string &initial_text, window *owner, uint64_t max_length)
    {
        auto dialog = make_shared<inputbox_window>(U"inputbox");
        dialog->set_prompt(prompt);
        dialog->set_max_length(max_length);
        dialog->set_text(initial_text);

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        dialog_context::wait(dialog, owner);
        return dialog->get_accepted() ? optional<u32string>{dialog->get_text()} : nullopt;
    }
}