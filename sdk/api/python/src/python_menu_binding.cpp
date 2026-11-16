#include "python_menu_binding.h"
#include "python_menubar_trampoline.h"
#include "python_menuitem_trampoline.h"
#include "python_menu_container_trampoline.h"
#include "python_control_binding.h"
#include "python_container_trampoline.h"
#include "drawing_image.h"
#include "easyvrui/control/menu_container.h"
#include "easyvrui/control/menubar.h"
#include "easyvrui/control/menuitem.h"
#include "easyvrui/control/window.h"
#include <pybind11/stl.h>
#include <memory>
#include <string>

namespace py = pybind11;
using namespace std;

void python_menu_binding::bind_type_list(py::module_ &module)
{
    using container_type = easyvrui::menu_container;
    py::class_<container_type, easyvrui::container_control, python_menu_container_trampoline<container_type>, py::smart_holder> container(module, "menu_container", py::dynamic_attr());
    container.def(py::init_alias<const u32string &, const u32string &>(), py::arg("name"), py::arg("type"));
    python_control_binding::bind_menu_container_protected<container_type, python_menu_container_trampoline<container_type>>(container);
    container.def("get_menubar", &container_type::get_menubar, py::return_value_policy::reference_internal);
    python_control_binding::bind_event<container_type>(container, "on_item_added", &container_type::on_item_added);
    python_control_binding::bind_event<container_type>(container, "on_item_removed", &container_type::on_item_removed);
    using item_type = easyvrui::menuitem;
    py::class_<item_type, container_type, python_menuitem_trampoline<item_type>, py::smart_holder> item(module, "menuitem", py::dynamic_attr());
    item.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<item_type>(item);
    python_control_binding::bind_menuitem_protected<item_type, python_menuitem_trampoline<item_type>>(item);
    python_control_binding::bind_attribute<item_type>(item, "text", &item_type::get_text, &item_type::set_text);
    python_control_binding::bind_attribute<item_type>(item, "shortcut", &item_type::get_shortcut, &item_type::set_shortcut);
    python_control_binding::bind_attribute<item_type>(item, "checkable", &item_type::get_checkable, &item_type::set_checkable);
    python_control_binding::bind_attribute<item_type>(item, "checked", &item_type::get_checked, &item_type::set_checked);
    python_control_binding::bind_attribute<item_type>(item, "separator", &item_type::get_separator, &item_type::set_separator);

    auto get_icon = [](const item_type &self)
    {
        return const_pointer_cast<drawing_image>(self.get_icon());
    };

    item.def_property("icon", get_icon, &item_type::set_icon);
    item.def("get_icon", get_icon);
    item.def("set_icon", &item_type::set_icon);
    python_control_binding::bind_event<item_type>(item, "on_text_changed", &item_type::on_text_changed);
    python_control_binding::bind_event<item_type>(item, "on_icon_changed", &item_type::on_icon_changed);
    python_control_binding::bind_event<item_type>(item, "on_shortcut_changed", &item_type::on_shortcut_changed);
    python_control_binding::bind_event<item_type>(item, "on_checkable_changed", &item_type::on_checkable_changed);
    python_control_binding::bind_event<item_type>(item, "on_checked_changed", &item_type::on_checked_changed);
    python_control_binding::bind_event<item_type>(item, "on_separator_changed", &item_type::on_separator_changed);
    python_control_binding::bind_event<item_type>(item, "on_opening", &item_type::on_opening);
    python_control_binding::bind_event<item_type>(item, "on_closed", &item_type::on_closed);
    using bar_type = easyvrui::menubar;
    py::class_<bar_type, container_type, python_menubar_trampoline<bar_type>, py::smart_holder> bar(module, "menubar", py::dynamic_attr());
    bar.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<bar_type>(bar);
    python_control_binding::bind_menubar_protected<bar_type, python_menubar_trampoline<bar_type>>(bar);
    python_control_binding::bind_attribute<bar_type>(bar, "font", &bar_type::get_font, &bar_type::set_font);
    python_control_binding::bind_attribute<bar_type>(bar, "row_height", &bar_type::get_row_height, &bar_type::set_row_height);
    bar.def("open", &bar_type::open);
    bar.def("close", &bar_type::close, py::arg("restore_focus") = true);
    bar.def("get_is_open", &bar_type::get_is_open);
    bar.def("get_is_submenu_open", &bar_type::get_is_submenu_open);
    bar.def("invoke_item", &bar_type::invoke_item);
    bar.def("hover_item", &bar_type::hover_item);
    bar.def("handle_key", &bar_type::handle_key, py::arg("key"), py::arg("shift") = false, py::arg("ctrl") = false, py::arg("alt") = false, py::arg("meta") = false);
    python_control_binding::bind_event<bar_type>(bar, "on_font_changed", &bar_type::on_font_changed);
    python_control_binding::bind_event<bar_type>(bar, "on_row_height_changed", &bar_type::on_row_height_changed);
    python_control_binding::bind_event<bar_type>(bar, "on_opening", &bar_type::on_opening);
    python_control_binding::bind_event<bar_type>(bar, "on_closed", &bar_type::on_closed);
    auto window = py::reinterpret_borrow<py::class_<easyvrui::window>>(module.attr("window"));
    window.def_property("menu", &easyvrui::window::get_menu, &easyvrui::window::set_menu);
    window.def("get_menu", &easyvrui::window::get_menu);
    window.def("set_menu", &easyvrui::window::set_menu);
    python_control_binding::bind_event<easyvrui::window>(window, "on_menu_changed", &easyvrui::window::on_menu_changed);
}