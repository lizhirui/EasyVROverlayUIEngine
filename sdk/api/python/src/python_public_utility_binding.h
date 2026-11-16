#pragma once

#include <pybind11/pybind11.h>

class python_public_utility_binding
{
    public:
        static void bind_function_list(pybind11::module_ &module);
};