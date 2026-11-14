#pragma once

#include "easyvr/control/grid.h"
#include <pybind11/pybind11.h>
#include <memory>

class python_grid_binding
{
    private:
        class trampoline;

        static easyvr::grid_value_t get_value(pybind11::handle value);
        static bool get_write_result(pybind11::handle value, std::u32string &error);
        static std::shared_ptr<PyObject> retain_object(pybind11::handle value);
        static void invoke_renderer(pybind11::handle callback, easyvr::render_context &context, const easyvr::grid &owner, const easyvr::grid_cell_render_t &cell);

    public:
        static void bind_type_list(pybind11::module_ &module);
};