#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class file_manager_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::button> button_computer;
        std::shared_ptr<easyvrui::button> button_up;
        std::shared_ptr<easyvrui::textbox> textbox_path;
        std::shared_ptr<easyvrui::button> button_go;
        std::shared_ptr<easyvrui::combobox> combobox_view;
        std::shared_ptr<easyvrui::listview> listview_navigation;
        std::shared_ptr<easyvrui::listview> listview_entry;
        std::shared_ptr<easyvrui::blank> blank_iconview_entry;
        std::shared_ptr<easyvrui::label> label_error;
        std::shared_ptr<easyvrui::button> button_open;
        std::shared_ptr<easyvrui::button> button_run_as_administrator;
        std::shared_ptr<easyvrui::button> button_refresh;

        explicit file_manager_window_ui(const std::u32string &name = U"file_manager_window_ui");
};