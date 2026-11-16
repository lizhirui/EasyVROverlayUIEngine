#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_toolbar_dialog_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::listbox> listbox_button;
        std::shared_ptr<easyvrui::label> label_name;
        std::shared_ptr<easyvrui::textbox> textbox_name;
        std::shared_ptr<easyvrui::label> label_icon;
        std::shared_ptr<easyvrui::image> image_icon;
        std::shared_ptr<easyvrui::button> button_choose_icon;
        std::shared_ptr<easyvrui::checkbox> checkbox_separator;
        std::shared_ptr<easyvrui::checkbox> checkbox_enabled;
        std::shared_ptr<easyvrui::label> label_tooltip;
        std::shared_ptr<easyvrui::textbox> textbox_tooltip;
        std::shared_ptr<easyvrui::label> label_error;
        std::shared_ptr<easyvrui::button> button_toolbar_add_button;
        std::shared_ptr<easyvrui::button> button_toolbar_add_separator;
        std::shared_ptr<easyvrui::button> button_remove;
        std::shared_ptr<easyvrui::button> button_up;
        std::shared_ptr<easyvrui::button> button_down;
        std::shared_ptr<easyvrui::button> button_confirm;
        std::shared_ptr<easyvrui::button> button_cancel;

        explicit designer_toolbar_dialog_ui(const std::u32string &name = U"designer_toolbar_dialog_ui");
};