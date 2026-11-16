#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_table_dialog_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::blank> blank_grid_content;
        std::shared_ptr<easyvrui::label> label_error;
        std::shared_ptr<easyvrui::button> button_add;
        std::shared_ptr<easyvrui::button> button_remove;
        std::shared_ptr<easyvrui::button> button_up;
        std::shared_ptr<easyvrui::button> button_down;
        std::shared_ptr<easyvrui::button> button_confirm;
        std::shared_ptr<easyvrui::button> button_cancel;

        explicit designer_table_dialog_ui(const std::u32string &name = U"designer_table_dialog_ui");
};