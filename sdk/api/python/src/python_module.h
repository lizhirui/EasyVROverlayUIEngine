#pragma once

#include "easyvr/common/value.h"
#include <pybind11/pybind11.h>
#include <exception>
#include <functional>

class python_module
{
    private:
        static std::function<void(const easyvr::json &)> create_completion(pybind11::object completion);
        static void translate_exception(std::exception_ptr error);
        static void run_application(const std::string &session_name);
        static void set_session_name(const std::string &session_name);
        static void shutdown_application();

    public:
        static void bind_module(pybind11::module_ &module);
};