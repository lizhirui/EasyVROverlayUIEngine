#pragma once

#include <pybind11/pybind11.h>

class primitive_binding
{
    private:
        class implementation;

    public:
        static void bind_function_list(pybind11::module_ &module);
};