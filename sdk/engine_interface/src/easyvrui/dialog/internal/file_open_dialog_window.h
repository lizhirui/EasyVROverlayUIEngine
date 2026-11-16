#pragma once

#include "file_dialog_window.h"
#include <filesystem>
#include <string>
#include <vector>

namespace easyvrui
{
    class file_open_dialog_window : public file_dialog_window
    {
        private:
            bool multi_select = false;
            std::vector<std::filesystem::path> selected_path_list;

            static std::u32string get_selection_text(const std::vector<std::filesystem::path> &path_list);

        protected:
            bool accept_file_path(const std::filesystem::path &value) override;
            void reset_file_choice() override;
            void entry_listview_selection_changed() override;
            bool try_confirm_selection() override;

        public:
            explicit file_open_dialog_window(const std::u32string &name);
            void set_multi_select(bool value);
            const std::vector<std::filesystem::path> &get_selected_path_list() const;
    };
}