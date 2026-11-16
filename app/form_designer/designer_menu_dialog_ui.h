#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_menu_dialog_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::listbox> listbox_menu;
        std::shared_ptr<easyvrui::label> label_name;
        std::shared_ptr<easyvrui::textbox> textbox_name;
        std::shared_ptr<easyvrui::label> label_text;
        std::shared_ptr<easyvrui::textbox> textbox_text;
        std::shared_ptr<easyvrui::label> label_shortcut;
        std::shared_ptr<easyvrui::checkbox> checkbox_shortcut_ctrl;
        std::shared_ptr<easyvrui::checkbox> checkbox_shortcut_alt;
        std::shared_ptr<easyvrui::checkbox> checkbox_shortcut_shift;
        std::shared_ptr<easyvrui::checkbox> checkbox_shortcut_win;
        std::shared_ptr<easyvrui::label> label_shortcut_key;
        std::shared_ptr<easyvrui::combobox> combobox_shortcut;
        std::shared_ptr<easyvrui::label> label_icon;
        std::shared_ptr<easyvrui::image> image_icon;
        std::shared_ptr<easyvrui::button> button_choose_icon;
        std::shared_ptr<easyvrui::label> label_checkable;
        std::shared_ptr<easyvrui::combobox> combobox_checkable;
        std::shared_ptr<easyvrui::label> label_checked;
        std::shared_ptr<easyvrui::combobox> combobox_checked;
        std::shared_ptr<easyvrui::label> label_enabled;
        std::shared_ptr<easyvrui::combobox> combobox_enabled;
        std::shared_ptr<easyvrui::label> label_visible;
        std::shared_ptr<easyvrui::combobox> combobox_visible;
        std::shared_ptr<easyvrui::button> button_left;
        std::shared_ptr<easyvrui::button> button_right;
        std::shared_ptr<easyvrui::button> button_up;
        std::shared_ptr<easyvrui::button> button_down;
        std::shared_ptr<easyvrui::button> button_add;
        std::shared_ptr<easyvrui::button> button_insert;
        std::shared_ptr<easyvrui::button> button_remove;
        std::shared_ptr<easyvrui::button> button_confirm;
        std::shared_ptr<easyvrui::button> button_cancel;

        explicit designer_menu_dialog_ui(const std::u32string &name = U"designer_menu_dialog_ui");
};