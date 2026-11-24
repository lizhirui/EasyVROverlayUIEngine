#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class screen_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::label> label_display;
        std::shared_ptr<easyvrui::combobox> combobox_display;
        std::shared_ptr<easyvrui::label> label_screen_error;
        std::shared_ptr<easyvrui::label> label_frame_rate;
        std::shared_ptr<easyvrui::screen> screen_view;

        explicit screen_window_ui(const std::u32string &name = U"screen_window_ui");
};