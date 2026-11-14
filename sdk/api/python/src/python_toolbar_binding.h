#pragma once

#include <pybind11/pybind11.h>

class python_toolbar_binding
{
    private:
        class button_trampoline;

    public:
        static void bind_type_list(pybind11::module_ &module);
};