#pragma once

#include "file_open_dialog.h"
#include <filesystem>
#include <optional>
#include <string>

namespace easyvrui
{
    struct file_save_dialog_option_t : file_dialog_option_t
    {
        std::u32string default_extension;
        bool confirm_overwrite = true;
    };

    ENGINE_INTERFACE_API std::optional<std::filesystem::path> file_save_dialog(const file_save_dialog_option_t &option = {}, window *owner = nullptr);
}