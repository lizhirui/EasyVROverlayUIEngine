#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class desktop_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::label> label_clock;
        std::shared_ptr<easyvrui::label> label_network;
        std::shared_ptr<easyvrui::label> label_heading;
        std::shared_ptr<easyvrui::button> button_add_app;
        std::shared_ptr<easyvrui::button> button_remove_app;
        std::shared_ptr<easyvrui::button> button_run_as_administrator;
        std::shared_ptr<easyvrui::button> button_refresh;
        std::shared_ptr<easyvrui::scrollpanel> scrollpanel_app;
        std::shared_ptr<easyvrui::label> label_error;

        explicit desktop_window_ui(const std::u32string &name = U"desktop_window_ui");
};