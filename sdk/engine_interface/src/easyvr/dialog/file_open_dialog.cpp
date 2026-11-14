#include "file_open_dialog.h"
#include "localization/language_pack.h"
#include <filesystem>
#include <string>
#include <system_error>

namespace easyvr
{
    file_open_dialog::file_open_dialog(const std::u32string &name) : file_dialog(name, language_pack::get_current().get_text(U"dialog_open_title"), language_pack::get_current().get_text(U"dialog_open"))
    {
    }

    bool file_open_dialog::accept_file_path(const std::filesystem::path &value)
    {
        std::error_code error;

        if(!std::filesystem::is_regular_file(value, error) || error)
        {
            set_status_text(language_pack::get_current().get_text(U"dialog_existing_file_required"));
            return false;
        }

        return true;
    }
}