#include "tabpage.h"
#include "tabcontrol.h"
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

    const u32string &tabpage::get_text() const
    {
        return text;
    }

    void tabpage::set_text(const u32string &value)
    {
        auto retained = get_retained_owner();

        if(text == value)
        {
            return;
        }

        auto previous = text;
        u32string next = value;
        text = next;

        if(auto owner = dynamic_cast<tabcontrol *>(get_parent()))
        {
            owner->notify_page_text_changed(*this);
        }

        notify_property_changed(U"text", previous, next, &on_text_changed);
    }

    void tabpage::render(render_context &context) const
    {
        context.draw_control(*this, false);
    }
}