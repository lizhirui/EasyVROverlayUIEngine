#include "python_listview_binding.h"
#include "python_grid_binding.h"
#include "python_control_binding.h"
#include "python_listview_trampoline.h"
#include "drawing_image.h"
#include "easyvrui/control/listview.h"
#include <pybind11/stl.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace std;

void python_listview_binding::bind_type_list(pybind11::module_ &module)
{
    pybind11::class_<easyvrui::listview_column_t>(module, "listview_column")
    .def(pybind11::init<>())
    .def_readwrite("text", &easyvrui::listview_column_t::text)

    .def_property("width", [](const easyvrui::listview_column_t &column)
    {
        return column.width;
    },

    [](easyvrui::listview_column_t &column, pybind11::handle width)
    {
        column.width = python_grid_binding::get_column_width(width);
    });

    pybind11::class_<easyvrui::listview_row_t>(module, "listview_row")
    .def(pybind11::init<>())
    .def_readwrite("id", &easyvrui::listview_row_t::id)
    .def_readwrite("cell_list", &easyvrui::listview_row_t::cell_list)
    .def_readwrite("icon", &easyvrui::listview_row_t::icon);
    using native_type = easyvrui::listview;
    pybind11::class_<native_type, easyvrui::grid, python_listview_trampoline<native_type>, pybind11::smart_holder> type(module, "listview", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_selection_control_protected<native_type, python_listview_trampoline<native_type>>(type);
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "notify_selection_changed", &python_listview_trampoline<native_type>::call_base_notify_selection_changed, pybind11::arg("previous"), pybind11::arg("previous_index"));
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "get_scroll_offset", &python_listview_trampoline<native_type>::call_base_get_scroll_offset);
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "set_scroll_offset", &python_listview_trampoline<native_type>::call_base_set_scroll_offset, pybind11::arg("value"));
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "get_horizontal_scroll_offset", &python_listview_trampoline<native_type>::call_base_get_horizontal_scroll_offset);
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "set_horizontal_scroll_offset", &python_listview_trampoline<native_type>::call_base_set_horizontal_scroll_offset, pybind11::arg("value"));
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "get_maximum_scroll_offset", &python_listview_trampoline<native_type>::call_base_get_maximum_scroll_offset);
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "get_maximum_horizontal_scroll_offset", &python_listview_trampoline<native_type>::call_base_get_maximum_horizontal_scroll_offset);
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "set_horizontal_scrollbar_enabled", &python_listview_trampoline<native_type>::call_base_set_horizontal_scrollbar_enabled, pybind11::arg("value"));
    python_control_binding::bind_base_method<native_type, python_listview_trampoline<native_type>>(type, "remap_row_selection", &python_listview_trampoline<native_type>::call_base_remap_row_selection, pybind11::arg("row_count"), pybind11::arg("mapper"));
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_row_list_changed", &native_type::on_row_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_double_click", &native_type::on_row_double_click);
    type.def_property("column_list", &native_type::get_listview_column_list, &native_type::set_column_list);
    type.def_property("row_list", &native_type::get_row_list, &native_type::set_row_list);
    type.def("get_column_list", &native_type::get_listview_column_list);
    type.def("get_listview_column_list", &native_type::get_listview_column_list);
    type.def("set_column_list", &native_type::set_column_list);
    type.def("get_row_list", &native_type::get_row_list);
    type.def("set_row_list", &native_type::set_row_list);
    type.def("get_vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible);
}