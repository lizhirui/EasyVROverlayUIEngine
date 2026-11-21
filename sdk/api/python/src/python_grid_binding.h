#pragma once

#include "easyvrui/control/grid.h"
#include <pybind11/pybind11.h>
#include <memory>

class python_grid_hook;

class python_grid_binding
{
    private:
        template <typename base_type>
        friend class python_grid_trampoline;

        static python_grid_hook &get_hook(easyvrui::grid &self);
        class callback_slot;

        static easyvrui::grid_value_t get_value(pybind11::handle value);
        static bool get_write_result(pybind11::handle value, std::u32string &error);
        static std::shared_ptr<PyObject> retain_object(pybind11::handle value);
        static void invoke_renderer(pybind11::handle callback, easyvrui::render_context &context, const easyvrui::grid &owner, const easyvrui::grid_cell_render_t &cell);

    public:
        static uint64_t get_column_width(pybind11::handle value);
        static void bind_type_list(pybind11::module_ &module);
};