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

    struct file_dialog_option_t
    {
        std::u32string title;
        std::u32string confirm_text;
        std::filesystem::path directory;
        std::u32string filename;
        std::vector<file_filter_t> filter_list;
        std::size_t filter_index = 0u;
        std::function<void(const std::filesystem::path &)> on_directory_changed;
        std::function<void(std::size_t)> on_filter_index_changed;
    };

    struct file_open_dialog_option_t : file_dialog_option_t
    {
        bool multi_select = false;
    };

    ENGINE_INTERFACE_API std::vector<std::filesystem::path> file_open_dialog(const file_open_dialog_option_t &option = {}, window *owner = nullptr);
}