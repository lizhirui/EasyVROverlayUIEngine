#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class configuration_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::label> label_info;
        std::shared_ptr<easyvrui::textbox> textbox_value;
        std::shared_ptr<easyvrui::button> button_ok;
        std::shared_ptr<easyvrui::button> button_cancel;

        explicit configuration_window_ui(const std::u32string &name = U"configuration_window_ui");
};