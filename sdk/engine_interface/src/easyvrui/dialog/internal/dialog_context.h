#pragma once

#include "dialog/dialog_result.h"
#include "dialog/file_open_dialog.h"
#include "dialog/messagebox.h"
#include <memory>
#include <mutex>

namespace easyvrui
{
    class window;
    class dialog_window;
    class file_dialog_window;

    class dialog_context
    {
        private:
            static std::mutex remembered_directory_mutex;
            static std::filesystem::path remembered_directory;

            static std::shared_ptr<window> get_owner(window *owner);
            static std::filesystem::path get_remembered_directory();

        public:
            static void remember_directory(const std::filesystem::path &directory);
            static dialog_result_t wait(const std::shared_ptr<dialog_window> &dialog, window *owner);
            static void show_message(const std::u32string &message, const std::u32string &title, messagebox_icon_t icon, window &owner);
            static void configure_file(file_dialog_window &dialog, const std::u32string &title, const std::filesystem::path &initial_directory, const std::u32string &initial_filename, const std::vector<file_filter_t> &filter_list, std::size_t filter_index, const std::u32string &confirm_text, const std::function<void(const std::filesystem::path &)> &directory_changed, const std::function<void(std::size_t)> &filter_changed);
    };
}