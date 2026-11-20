#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_tree_dialog_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::listbox> listbox_node;
        std::shared_ptr<easyvrui::label> label_name;
        std::shared_ptr<easyvrui::textbox> textbox_name;
        std::shared_ptr<easyvrui::label> label_text;
        std::shared_ptr<easyvrui::textbox> textbox_text;
        std::shared_ptr<easyvrui::checkbox> checkbox_expanded;
        std::shared_ptr<easyvrui::label> label_error;
        std::shared_ptr<easyvrui::button> button_left;
        std::shared_ptr<easyvrui::button> button_right;
        std::shared_ptr<easyvrui::button> button_up;
        std::shared_ptr<easyvrui::button> button_down;
        std::shared_ptr<easyvrui::button> button_add;
        std::shared_ptr<easyvrui::button> button_insert;
        std::shared_ptr<easyvrui::button> button_remove;
        std::shared_ptr<easyvrui::button> button_confirm;
        std::shared_ptr<easyvrui::button> button_cancel;

        explicit designer_tree_dialog_ui(const std::u32string &name = U"designer_tree_dialog_ui");
};