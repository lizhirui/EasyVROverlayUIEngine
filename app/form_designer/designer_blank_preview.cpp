#include "designer_blank_preview.h"
#include <easyvrui.h>
#include <string>

void designer_blank_preview::render(easyvrui::render_context &context) const
{
    render_placeholder(context, context.get_rectangle(*this));
}

designer_blank_preview::designer_blank_preview(const std::u32string &name) : easyvrui::blank(name)
{
    visible = true;
}

void designer_blank_preview::render_placeholder(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle)
{
    context.fill(rectangle, BACKGROUND_COLOR);
}

bool designer_blank_preview::get_visible() const
{
    return true;
}