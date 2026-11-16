#include "python_blank_binding.h"
#include "python_blank_trampoline.h"
#include "python_error.h"
#include "easyvrui/common/error.h"
#include "easyvrui/control/blank.h"
#include "easyvrui/control/control.h"
#include <Python.h>
#include <pybind11/pybind11.h>
#include <algorithm>
#include <string>
#include <string_view>

using namespace std;

bool python_blank_binding::is_hidden_name(string_view name)
{
    return ranges::find(HIDDEN_NAME_LIST, name) != HIDDEN_NAME_LIST.end();
}

pybind11::object python_blank_binding::get_attribute(pybind11::handle self, const pybind11::str &name)
{
    auto text = name.cast<string>();

    if(is_hidden_name(text))
    {
        python_error::raise_error(pybind11::handle(PyExc_AttributeError), string(easyvrui::get_language_key(easyvrui::error_key_t::unknown_property)), {text}, python_error::get_caller_diagnostic());
    }

    auto result = PyObject_GenericGetAttr(self.ptr(), name.ptr());

    if(result == nullptr)
    {
        throw pybind11::error_already_set();
    }

    return pybind11::reinterpret_steal<pybind11::object>(result);
}

void python_blank_binding::set_attribute(pybind11::handle self, const pybind11::str &name, pybind11::handle value)
{
    auto text = name.cast<string>();

    if(is_hidden_name(text))
    {
        python_error::raise_error(pybind11::handle(PyExc_AttributeError), string(easyvrui::get_language_key(easyvrui::error_key_t::unknown_property)), {text}, python_error::get_caller_diagnostic());
    }

    if(PyObject_GenericSetAttr(self.ptr(), name.ptr(), value.ptr()) != 0)
    {
        throw pybind11::error_already_set();
    }
}

void python_blank_binding::bind_type(pybind11::module_ &module)
{
    pybind11::class_<easyvrui::blank, easyvrui::control, python_blank_trampoline, pybind11::smart_holder>(module, "blank", pybind11::dynamic_attr())
    .def(pybind11::init_alias<const u32string &>(), pybind11::arg("name"))
    .def("__getattribute__", &get_attribute)
    .def("__setattr__", &set_attribute);
}