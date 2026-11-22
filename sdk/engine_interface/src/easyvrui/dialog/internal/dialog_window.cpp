#include "dialog_window.h"
#include "common/value.h"

namespace easyvrui
{
    dialog_window::dialog_window(const std::u32string &name) : window(name)
    {
        set_show_close_button(true);
        set_resizable(false);
        set_scalable(false);
        set_curvature_adjustable(false);
    }

    bool dialog_window::complete(dialog_result_t value)
    {
        auto previous = get_dialog_result();
        set_dialog_result(value);

        if(get_closed())
        {
            return true;
        }

        if((get_dialog_result() == value) && close())
        {
            return true;
        }

        set_dialog_result(previous);
        return false;
    }
}