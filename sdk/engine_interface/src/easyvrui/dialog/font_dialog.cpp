#include "font_dialog.h"
#include "internal/font_dialog_window.h"
#include "internal/dialog_context.h"
#include <memory>
#include <optional>
#include <string>

namespace easyvrui
{
    using namespace std;

    optional<font_t> font_dialog(const font_t &font, const u32string &title, window *owner, optional<font_t> default_font)
    {
        auto dialog = make_shared<font_dialog_window>(U"font_dialog");
        dialog->set_font(font);
        dialog->set_default_font(default_font.value_or(font));

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        auto result = dialog_context::wait(dialog, owner);
        return (!dialog_context::is_cancelled(result) && dialog->get_accepted()) ? optional<font_t>{dialog->get_font()} : nullopt;
    }
}