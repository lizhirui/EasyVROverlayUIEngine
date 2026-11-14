#include "designer_move_dialog.h"
#include <filesystem>
#include <string>
#include <system_error>

using namespace std;

bool designer_move_dialog::accept_file_path(const filesystem::path &value)
{
    error_code error;
    bool exists = filesystem::exists(value, error);

    if(error)
    {
        return file_save_dialog::accept_file_path(value);
    }

    if(exists)
    {
        bool same = !source_path.empty() && filesystem::equivalent(source_path, value, error);

        if(!same || error)
        {
            set_status_text(language.get_text(U"designer_move_target_exists"));
            return false;
        }
    }

    return file_save_dialog::accept_file_path(value);
}

designer_move_dialog::designer_move_dialog(const u32string &name) : file_save_dialog(name)
{
    set_confirm_overwrite(false);
}

void designer_move_dialog::set_source_path(const filesystem::path &value)
{
    source_path = value.empty() ? filesystem::path{} : filesystem::absolute(value).lexically_normal();
}