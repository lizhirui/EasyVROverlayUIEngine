#include "python_listview_binding.h"
#include "python_control_binding.h"
#include "python_control_trampoline.h"
#include "python_selection_trampoline.h"
#include "drawing_image.h"
#include "easyvr/control/listview.h"
#include <pybind11/stl.h>
#include <memory>
#include <string>
#include <vector>

using namespace std;

void python_listview_binding::bind_type_list(pybind11::module_ &module)
{
    pybind11::class_<easyvr::listview_column_t>(module, "listview_column")
    .def(pybind11::init<>())
    .def_readwrite("text", &easyvr::listview_column_t::text)
    .def_readwrite("width", &easyvr::listview_column_t::width);
    pybind11::class_<easyvr::listview_row_t>(module, "listview_row")
    .def(pybind11::init<>())
    .def_readwrite("id", &easyvr::listview_row_t::id)
    .def_readwrite("cell_list", &easyvr::listview_row_t::cell_list)
    .def_readwrite("icon", &easyvr::listview_row_t::icon);
    using native_type = easyvr::listview;
    pybind11::class_<native_type, easyvr::grid, python_selection_trampoline<native_type>, pybind11::smart_holder> type(module, "listview", pybind11::dynamic_attr());
    type.def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"));
    python_control_binding::bind_render<native_type>(type);
    python_control_binding::bind_property_table<native_type>(type);
    python_control_binding::bind_state<native_type>(type);
    python_control_binding::bind_selection<native_type>(type);
    python_control_binding::bind_event<native_type>(type, "on_row_list_changed", &native_type::on_row_list_changed);
    python_control_binding::bind_event<native_type>(type, "on_row_double_click", &native_type::on_row_double_click);
    type.def_property("column_list", &native_type::get_listview_column_list, &native_type::set_column_list);
    type.def_property("row_list", &native_type::get_row_list, &native_type::set_row_list);
    type.def("get_column_list", &native_type::get_listview_column_list);
    type.def("set_column_list", &native_type::set_column_list);
    type.def("get_row_list", &native_type::get_row_list);
    type.def("set_row_list", &native_type::set_row_list);
    type.def("get_vertical_scrollbar_visible", &native_type::get_vertical_scrollbar_visible);
}