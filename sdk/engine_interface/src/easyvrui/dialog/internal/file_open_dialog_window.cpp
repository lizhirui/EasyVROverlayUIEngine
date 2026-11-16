#include "file_open_dialog_window.h"
#include "localization/language_pack.h"
#include "common/text_encoding.h"
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace easyvrui
{
    using namespace std;

    u32string file_open_dialog_window::get_selection_text(const vector<filesystem::path> &path_list)
    {
        u32string result;

        for(const auto &path : path_list)
        {
            if(!result.empty())
            {
                result += U" ";
            }

            result += (U"\"" + path.filename().u32string()) + U"\"";
        }

        return result;
    }

    void file_open_dialog_window::reset_file_choice()
    {
        selected_path_list.clear();
    }

    bool file_open_dialog_window::accept_file_path(const filesystem::path &value)
    {
        error_code error;

        if(!filesystem::is_regular_file(value, error) || error)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_existing_file_required"));
            return false;
        }

        selected_path_list = {value};
        return true;
    }

    void file_open_dialog_window::entry_listview_selection_changed()
    {
        file_dialog_window::entry_listview_selection_changed();

        if(multi_select)
        {
            auto path_list = get_selected_file_list();

            if(path_list.size() > size_t{1u})
            {
                set_filename(get_selection_text(path_list));
            }
        }
    }

    bool file_open_dialog_window::try_confirm_selection()
    {
        if(!multi_select)
        {
            return false;
        }

        auto path_list = get_selected_file_list();

        if((path_list.size() <= size_t{1u}) || (get_filename() != get_selection_text(path_list)))
        {
            return false;
        }

        json result = json::array();

        for(const auto &path : path_list)
        {
            error_code error;

            if(!filesystem::is_regular_file(path, error) || error)
            {
                set_status_text(language_pack::get_current().get_text(U"dialog_existing_file_required"));
                return true;
            }

            result.push_back(convert_u32str_to_str(path.u32string()));
        }

        selected_path_list = path_list;

        if(!close(result))
        {
            selected_path_list.clear();
        }

        return true;
    }

    file_open_dialog_window::file_open_dialog_window(const u32string &name) : file_dialog_window(name, language_pack::get_current().get_text(U"dialog_open_title"), language_pack::get_current().get_text(U"dialog_open"))
    {
    }

    void file_open_dialog_window::set_multi_select(bool value)
    {
        multi_select = value;
        configure_multi_select(value);
    }

    const vector<filesystem::path> &file_open_dialog_window::get_selected_path_list() const
    {
        return selected_path_list;
    }
}