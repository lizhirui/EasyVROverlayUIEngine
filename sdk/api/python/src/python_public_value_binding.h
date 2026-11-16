#pragma once

#include <pybind11/pybind11.h>

class python_public_value_binding
{
    private:
        static void bind_reference_value(pybind11::module_ &module);
        static void bind_keyboard_value(pybind11::module_ &module);
        static void bind_application_value(pybind11::module_ &module);
        static void bind_language_value(pybind11::module_ &module);
        static void bind_value_operation(pybind11::module_ &module);

    public:
        static void bind_type_list(pybind11::module_ &module);
};