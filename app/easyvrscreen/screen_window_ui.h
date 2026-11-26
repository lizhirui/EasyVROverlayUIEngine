#pragma once

#include <easyvrui.h>
#include <memory>
#include <string>

class screen_window_ui : public easyvrui::window
{
    public:
        std::shared_ptr<easyvrui::screen> screen_display;

        explicit screen_window_ui(const std::u32string &name = U"screen_window_ui");
};