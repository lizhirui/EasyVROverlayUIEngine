#pragma once

#include <pybind11/pybind11.h>

class python_protected_access
{
    private:
        static constexpr char KEY_PROTECTED_NAME_SET[] = "_native_protected_name_set";

        static pybind11::set get_name_set(pybind11::handle type);

    public:
        static void mark_method(pybind11::handle type, const char *name);
        static void mark_public(pybind11::handle type, const char *name);
        static void require_access(pybind11::handle instance, const char *name);
        static pybind11::object get_attribute(pybind11::object instance, const pybind11::str &name);
};