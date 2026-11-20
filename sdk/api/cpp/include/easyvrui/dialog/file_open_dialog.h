#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace easyvrui
{
    class window;

    struct file_filter_t
    {
        std::u32string name;
        std::vector<std::u32string> pattern_list;
    };

    ENGINE_INTERFACE_API std::vector<std::filesystem::path> file_open_dialog(const std::u32string &title = U"", const std::filesystem::path &initial_directory = {}, const std::u32string &initial_filename = U"", const std::vector<file_filter_t> &filter_list = {}, std::size_t filter_index = 0u, bool multi_select = false, const std::u32string &confirm_text = U"", window *owner = nullptr, std::function<void(const std::filesystem::path &)> directory_changed = {}, std::function<void(std::size_t)> filter_changed = {});
}