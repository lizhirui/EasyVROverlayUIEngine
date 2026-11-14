#include "toolseparator.h"
#include "render/render_context.h"
#include <algorithm>

namespace easyvr
{
    using namespace std;

    toolseparator::toolseparator(const u32string &name) : control(name, U"toolseparator")
    {
        set_background_color(0u);
        set_enabled(false);
    }

    void toolseparator::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return;
        }

        double inset = min(VERTICAL_PADDING, rectangle.height * 0.5);
        double left = rectangle.left + (rectangle.width * 0.5);

        if(rectangle.height <= (inset * 2.0))
        {
            return;
        }

        context.push_clip(rectangle);
        context.draw_line(left, rectangle.top + inset, left, (rectangle.top + rectangle.height) - inset, render_style::NORMAL_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }
}