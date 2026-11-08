#include "tabpage.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include <string>

namespace easyvr
{
    tabpage::tabpage(const u32string &name) : panel(name, U"tabpage")
    {
    }

    tabpage::~tabpage()
    {
        try
        {
            get_runtime().detach_control(*this);
        }
        catch(...)
        {
        }
    }

    void tabpage::render(render_context &context) const
    {
        context.draw_control(*this, false);
    }
}