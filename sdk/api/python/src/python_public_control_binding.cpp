#include "python_public_control_binding.h"
#include "python_protected_access.h"
#include "python_rect.h"
#include "easyvrui/control/control.h"
#include "easyvrui/control/listbox.h"
#include "easyvrui/control/menubar.h"
#include "easyvrui/control/menuitem.h"
#include "easyvrui/control/scrollpanel.h"
#include "easyvrui/control/window.h"
#include "easyvrui/render/render_context.h"

void python_public_control_binding::bind_type_list(pybind11::module_ &module)
{
    auto list_box = pybind11::reinterpret_borrow<pybind11::class_<easyvrui::listbox>>(module.attr("listbox"));
    list_box.def("is_scrollbar_at", &easyvrui::listbox::is_scrollbar_at, pybind11::arg("local_x"), pybind11::arg("local_y"));
    list_box.def("get_vertical_scrollbar_visible", &easyvrui::listbox::get_vertical_scrollbar_visible);
    list_box.def("begin_scrollbar_drag", &easyvrui::listbox::begin_scrollbar_drag, pybind11::arg("local_x"), pybind11::arg("local_y"));
    list_box.def("update_scrollbar_drag", &easyvrui::listbox::update_scrollbar_drag, pybind11::arg("local_x"), pybind11::arg("local_y"));
    list_box.def("end_scrollbar_drag", &easyvrui::listbox::end_scrollbar_drag);
    python_protected_access::mark_public(list_box, "get_vertical_scrollbar_visible");
    python_protected_access::mark_public(list_box, "begin_scrollbar_drag");
    python_protected_access::mark_public(list_box, "update_scrollbar_drag");
    python_protected_access::mark_public(list_box, "end_scrollbar_drag");
    auto menu_bar = pybind11::reinterpret_borrow<pybind11::class_<easyvrui::menubar>>(module.attr("menubar"));
    menu_bar.def("get_item_rectangle", &easyvrui::menubar::get_item_rectangle, pybind11::arg("item"));
    menu_bar.def("get_popup_rectangle", &easyvrui::menubar::get_popup_rectangle, pybind11::arg("item"));
    menu_bar.def("get_item_at", &easyvrui::menubar::get_item_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::return_value_policy::reference_internal);
    menu_bar.def("contains_point", &easyvrui::menubar::contains_point, pybind11::arg("left"), pybind11::arg("top"));
    menu_bar.def("notify_structure_changed", &easyvrui::menubar::notify_structure_changed);
    auto scroll_panel = pybind11::reinterpret_borrow<pybind11::class_<easyvrui::scrollpanel>>(module.attr("scrollpanel"));
    scroll_panel.def("get_viewport_rectangle", &easyvrui::scrollpanel::get_viewport_rectangle, pybind11::arg("rectangle"));
    scroll_panel.def_static("get_unclipped_rectangle", &easyvrui::scrollpanel::get_unclipped_rectangle, pybind11::arg("item"));

    scroll_panel.def_static("get_clipped_rectangle", [](const easyvrui::control &item)
    {
        return python_rect(easyvrui::scrollpanel::get_clipped_rectangle(item));
    },
    pybind11::arg("item"));
    auto surface = pybind11::reinterpret_borrow<pybind11::class_<easyvrui::window>>(module.attr("window"));
    surface.def("get_menu_area_rectangle", &easyvrui::window::get_menu_area_rectangle);
}