#pragma once

#include <easyvrui/control/panel.h>
#include <string>

class screen_toolbar_panel : public easyvrui::panel
{
    protected:
        void render(easyvrui::render_context &context) const override;

    public:
        explicit screen_toolbar_panel(const std::u32string &name);
};