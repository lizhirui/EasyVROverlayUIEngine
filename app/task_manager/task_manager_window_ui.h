#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class task_manager_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::tabcontrol> tabcontrol_page;
        std::shared_ptr<easyvrui::tabpage> tabpage_window;
        std::shared_ptr<easyvrui::listview> listview_window;
        std::shared_ptr<easyvrui::label> label_window_hint;
        std::shared_ptr<easyvrui::tabpage> tabpage_detail;
        std::shared_ptr<easyvrui::listview> listview_detail;
        std::shared_ptr<easyvrui::tabpage> tabpage_gpu;
        std::shared_ptr<easyvrui::combobox> combobox_gpu_adapter;
        std::shared_ptr<easyvrui::label> label_gpu_summary;
        std::shared_ptr<easyvrui::button> button_gpu_group;
        std::shared_ptr<easyvrui::listview> listview_gpu;
        std::shared_ptr<easyvrui::button> button_end;
        std::shared_ptr<easyvrui::button> button_refresh;

        explicit task_manager_window_ui(const std::u32string &name = U"task_manager_window_ui");
};