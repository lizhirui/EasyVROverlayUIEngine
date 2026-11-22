#pragma once

#include <easyvrui.h>
#include <string>

class designer_preview_window : public easyvrui::window
{
    public:
        explicit designer_preview_window(const std::u32string &name);
        void set_visible(bool value) override;
};