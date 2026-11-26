#include "file_save_dialog.h"
#include "internal/file_save_dialog_window.h"
#include "internal/dialog_context.h"
#include <filesystem>
#include <memory>
#include <optional>

namespace easyvrui
{
    using namespace std;

    optional<filesystem::path> file_save_dialog(const u32string &title, const filesystem::path &initial_directory, const u32string &initial_filename, const vector<file_filter_t> &filter_list, size_t filter_index, const u32string &default_extension, bool confirm_overwrite, const u32string &confirm_text, window *owner, function<void(const filesystem::path &)> directory_changed, function<void(size_t)> filter_changed)
    {
        auto dialog = make_shared<file_save_dialog_window>(U"file_save_dialog");
        dialog_context::configure_file(*dialog, title, initial_directory, initial_filename, filter_list, filter_index, confirm_text, directory_changed, filter_changed);
        dialog->set_default_extension(default_extension);
        dialog->set_confirm_overwrite(confirm_overwrite);
        auto result = dialog_context::wait(dialog, owner);

        if((result != dialog_result_t::ok) || dialog->get_selected_path().empty())
        {
            return nullopt;
        }

        filesystem::path path(dialog->get_selected_path());
        dialog_context::remember_directory(path.parent_path());
        return path;
    }
}