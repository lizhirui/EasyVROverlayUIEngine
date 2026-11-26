#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class screen_toolbar_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::panel> panel_toolbar;
        std::shared_ptr<easyvrui::label> label_monitor;
        std::shared_ptr<easyvrui::checkbox> checkbox_pointer;
        std::shared_ptr<easyvrui::checkbox> checkbox_keyboard;
        std::shared_ptr<easyvrui::checkbox> checkbox_virtual_keyboard;
        std::shared_ptr<easyvrui::checkbox> checkbox_ime;
        std::shared_ptr<easyvrui::label> label_frame_rate;
        std::shared_ptr<easyvrui::button> button_pin;
        std::shared_ptr<easyvrui::button> button_reset_default;
        std::shared_ptr<easyvrui::button> button_exit;

        explicit screen_toolbar_ui(const std::u32string &name = U"screen_toolbar_ui");
};