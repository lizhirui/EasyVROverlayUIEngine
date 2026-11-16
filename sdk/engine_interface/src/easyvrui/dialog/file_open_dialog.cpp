#include "file_open_dialog.h"
#include "internal/file_open_dialog_window.h"
#include "internal/dialog_context.h"
#include <filesystem>
#include <memory>
#include <vector>

namespace easyvrui
{
    using namespace std;

    vector<filesystem::path> file_open_dialog(const file_open_dialog_option_t &option, window *owner)
    {
        auto dialog = make_shared<file_open_dialog_window>(U"file_open_dialog");
        dialog_context::configure_file(*dialog, option);
        dialog->set_multi_select(option.multi_select);
        auto result = dialog_context::wait(dialog, owner);

        if(dialog_context::is_cancelled(result))
        {
            return {};
        }

        return dialog->get_selected_path_list();
    }
}