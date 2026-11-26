#include "file_open_dialog.h"
#include "internal/file_open_dialog_window.h"
#include "internal/dialog_context.h"
#include <filesystem>
#include <memory>
#include <vector>

namespace easyvrui
{
    using namespace std;

    vector<filesystem::path> file_open_dialog(const u32string &title, const filesystem::path &initial_directory, const u32string &initial_filename, const vector<file_filter_t> &filter_list, size_t filter_index, bool multi_select, const u32string &confirm_text, window *owner, function<void(const filesystem::path &)> directory_changed, function<void(size_t)> filter_changed)
    {
        auto dialog = make_shared<file_open_dialog_window>(U"file_open_dialog");
        dialog_context::configure_file(*dialog, title, initial_directory, initial_filename, filter_list, filter_index, confirm_text, directory_changed, filter_changed);
        dialog->set_multi_select(multi_select);
        auto result = dialog_context::wait(dialog, owner);

        if(result != dialog_result_t::ok)
        {
            return {};
        }

        const auto &path_list = dialog->get_selected_path_list();

        if(!path_list.empty())
        {
            dialog_context::remember_directory(path_list.front().parent_path());
        }

        return path_list;
    }
}