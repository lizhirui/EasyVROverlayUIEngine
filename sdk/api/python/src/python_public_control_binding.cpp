#include "python_public_control_binding.h"
#include "easyvrui/control/listbox.h"

void python_public_control_binding::bind_type_list(pybind11::module_ &module)
{
    auto list_box = pybind11::reinterpret_borrow<pybind11::class_<easyvrui::listbox>>(module.attr("listbox"));
    list_box.def_property_readonly("vertical_scrollbar_visible", &easyvrui::listbox::get_vertical_scrollbar_visible);
}