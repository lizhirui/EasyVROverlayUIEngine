#pragma once

#include "easyvrui/common/error_diagnostic.h"
#include <pybind11/pybind11.h>
#include <source_location>
#include <string>
#include <vector>

class python_error
{
    public:
        static easyvrui::error_diagnostic get_caller_diagnostic(const std::source_location &location = std::source_location::current());
        static pybind11::object create_error(pybind11::handle type, const std::string &key, const std::vector<std::string> &argument_list = {}, const easyvrui::error_diagnostic &diagnostic = easyvrui::error_diagnostic(std::source_location::current()));
        [[noreturn]] static void raise_error(pybind11::handle type, const std::string &key, const std::vector<std::string> &argument_list = {}, const easyvrui::error_diagnostic &diagnostic = easyvrui::error_diagnostic(std::source_location::current()));
};