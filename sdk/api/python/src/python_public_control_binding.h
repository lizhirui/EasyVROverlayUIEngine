#pragma once

#include <pybind11/pybind11.h>

class python_public_control_binding
{
    public:
        static void bind_type_list(pybind11::module_ &module);
};