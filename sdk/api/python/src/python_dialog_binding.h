#pragma once

#include <pybind11/pybind11.h>
#include <cstdint>

class python_dialog_binding
{
    private:
        static uint32_t get_color(pybind11::handle value);

    public:
        static void bind_type_list(pybind11::module_ &module);
};