#pragma once

#include <pybind11/pybind11.h>

class python_input
{
    private:
        class provider_trampoline;

    public:
        static void bind_type_list(pybind11::module_ &module);
};