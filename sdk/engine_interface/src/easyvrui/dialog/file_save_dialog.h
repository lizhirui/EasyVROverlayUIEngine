#pragma once

#include "file_open_dialog.h"
#include <filesystem>
#include <optional>
#include <string>

namespace easyvrui
{
    ENGINE_INTERFACE_API std::optional<std::filesystem::path> file_save_dialog(const std::u32string &title = U"", const std::filesystem::path &initial_directory = {}, const std::u32string &initial_filename = U"", const std::vector<file_filter_t> &filter_list = {}, std::size_t filter_index = 0u, const std::u32string &default_extension = U"", bool confirm_overwrite = true, const std::u32string &confirm_text = U"", window *owner = nullptr, std::function<void(const std::filesystem::path &)> directory_changed = {}, std::function<void(std::size_t)> filter_changed = {});
}