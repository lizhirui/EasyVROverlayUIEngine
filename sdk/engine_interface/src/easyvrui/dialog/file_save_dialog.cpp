#include "file_save_dialog.h"
#include "internal/file_save_dialog_window.h"
#include "internal/dialog_context.h"
#include <filesystem>
#include <memory>
#include <optional>

namespace easyvrui
{
    using namespace std;

    optional<filesystem::path> file_save_dialog(const file_save_dialog_option_t &option, window *owner)
    {
        auto dialog = make_shared<file_save_dialog_window>(U"file_save_dialog");
        dialog_context::configure_file(*dialog, option);
        dialog->set_default_extension(option.default_extension);
        dialog->set_confirm_overwrite(option.confirm_overwrite);
        auto result = dialog_context::wait(dialog, owner);

        if((dialog_context::is_cancelled(result)) || dialog->get_selected_path().empty())
        {
            return nullopt;
        }

        return filesystem::path(dialog->get_selected_path());
    }
}