#include "dialog_window.h"
#include "control/reference_object.h"
#include "geometry/vec3.h"

namespace easyvr
{
    dialog_window::dialog_window(const std::u32string &name) : window(name)
    {
        set_show_close_button(true);
        set_resizable(false);
        set_curvature_adjustable(false);
    }

    std::shared_ptr<dialog_future> dialog_window::show_dialog(window &owner_window)
    {
        set_physical_scale(owner_window.get_physical_scale());
        set_reference_object(reference_object_t{reference_object_type_t::window, owner_window.get_id()});
        set_position(vec3_t{DIALOG_LEFT_OFFSET, DIALOG_TOP_OFFSET, DIALOG_DEPTH_OFFSET});
        return window::show_dialog(owner_window);
    }
}