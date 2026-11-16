#include "dialog_window.h"
#include "common/value.h"

namespace easyvrui
{
    dialog_window::dialog_window(const std::u32string &name) : window(name)
    {
        set_show_close_button(true);
        set_resizable(false);
        set_curvature_adjustable(false);
    }

    const json &dialog_window::get_result_value() const
    {
        return result_value;
    }

    bool dialog_window::close(const json &result, bool force)
    {
        auto previous = result_value;
        result_value = result;

        if(!window::close(result, force))
        {
            result_value = previous;
            return false;
        }

        return true;
    }
}