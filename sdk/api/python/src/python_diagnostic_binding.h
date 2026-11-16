#pragma once

#include "easyvrui/common/error_diagnostic.h"
#include <pybind11/pybind11.h>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

class python_diagnostic_binding
{
    private:
        enum class exception_type_t : uint32_t
        {
            engine,
            request,
            invalid_argument,
            runtime
        };

        static constexpr char KEY_TYPE[] = "_native_exception_type";
        static constexpr char KEY_DIAGNOSTIC[] = "_native_diagnostic";
        static constexpr char KEY_ARGUMENT_LIST[] = "_native_argument_list";
        static constexpr char KEY_LANGUAGE[] = "_native_language_key";
        static constexpr char KEY_NATIVE_KEY[] = "_native_key";
        static constexpr char MODULE_NAME[] = "engine_interface_native";

        static easyvrui::error_diagnostic get_diagnostic_value(pybind11::handle value);
        static easyvrui::error_diagnostic get_location(pybind11::handle value, const std::string &condition);
        static pybind11::object get_exception_class(exception_type_t type);
        static pybind11::object get_semantic_key(pybind11::handle python_type, const std::string &key);
        static void initialize_error(pybind11::handle value, const std::string &message, const easyvrui::error_diagnostic &diagnostic, const std::string &key, const std::vector<std::string> &argument_list, pybind11::handle native_key);
        static void translate_standard_exception(pybind11::handle type, const std::exception &error);
        static void bind_exception_interface(pybind11::handle python_type, exception_type_t type);
        static void bind_diagnostic_type(pybind11::module_ &module);
        static void bind_exception_type(pybind11::module_ &module);
        static void bind_style_type(pybind11::module_ &module);

    public:
        static bool is_error_type(pybind11::handle type);
        static pybind11::object create_error(pybind11::handle type, const std::string &message, const easyvrui::error_diagnostic &diagnostic, const std::string &key, const std::vector<std::string> &argument_list);
        static void translate_exception(std::exception_ptr error);
        static void bind_type_list(pybind11::module_ &module);
};