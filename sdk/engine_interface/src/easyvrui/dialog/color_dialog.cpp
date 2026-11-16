#include "color_dialog.h"
#include "internal/color_dialog_window.h"
#include "internal/dialog_context.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace easyvrui
{
    using namespace std;

    optional<uint32_t> color_dialog(uint32_t color, const u32string &title, window *owner, optional<uint32_t> default_color)
    {
        auto dialog = make_shared<color_dialog_window>(U"color_dialog");
        dialog->set_color(color);
        dialog->set_default_color(default_color.value_or(color));

        if(!title.empty())
        {
            dialog->set_title(title);
        }

        auto result = dialog_context::wait(dialog, owner);
        return (!dialog_context::is_cancelled(result) && dialog->get_accepted()) ? optional<uint32_t>{dialog->get_color()} : nullopt;
    }
}