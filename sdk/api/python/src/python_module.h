#pragma once

#include <pybind11/pybind11.h>
#include <exception>

class python_module
{
    private:
        static void translate_exception(std::exception_ptr error);
        static void run_application();
        static void shutdown_application();

    public:
        static void bind_module(pybind11::module_ &module);
};