#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class designer_image_dialog_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::image> image_preview;
        std::shared_ptr<easyvrui::label> label_dimension;
        std::shared_ptr<easyvrui::button> button_image_replace;
        std::shared_ptr<easyvrui::button> button_image_clear;
        std::shared_ptr<easyvrui::button> button_icon_default;
        std::shared_ptr<easyvrui::button> button_confirm;
        std::shared_ptr<easyvrui::button> button_cancel;

        explicit designer_image_dialog_ui(const std::u32string &name = U"designer_image_dialog_ui");
};