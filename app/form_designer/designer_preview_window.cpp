#include "designer_preview_window.h"
#include <easyvrui.h>
#include <string>

using namespace std;

designer_preview_window::designer_preview_window(const u32string &name) : window(name)
{
    control::set_visible(true);
}

void designer_preview_window::set_visible(bool value)
{
    control::set_visible(value);
}

void designer_preview_window::render(easyvrui::render_context &context) const
{
    render_window_frame(context, false);
}