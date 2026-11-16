#include "tabpage.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include <string>

namespace easyvrui
{
    tabpage::tabpage(const u32string &name) : panel(name, U"tabpage")
    {
    }

    tabpage::~tabpage()
    {
        if(!get_has_runtime())
        {
            return;
        }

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