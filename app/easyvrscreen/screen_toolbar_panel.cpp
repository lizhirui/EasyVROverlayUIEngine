#include "screen_toolbar_panel.h"
#include <easyvrui/render/render_context.h>

screen_toolbar_panel::screen_toolbar_panel(const std::u32string &name) : easyvrui::panel(name)
{
}

void screen_toolbar_panel::render(easyvrui::render_context &context) const
{
    context.draw_control(*this, false);
}