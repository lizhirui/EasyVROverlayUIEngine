#pragma once

#include "easyvrui/common/value.h"
#include <json.hpp>
#include <pybind11/pybind11.h>
#include <exception>
#include <functional>
#include <memory>
#include <pybind11/stl.h>

class python_module
{
    private:
        static std::shared_ptr<pybind11::object> retain_completion(pybind11::object completion);
        static pybind11::object get_completion_error(std::exception_ptr error);

        template <typename value_type>
        static std::function<void(value_type, std::exception_ptr)> create_typed_completion(pybind11::object completion)
        {
            auto retained = retain_completion(std::move(completion));

            return [retained](value_type value, std::exception_ptr error)
            {
                pybind11::gil_scoped_acquire gil;
                (*retained)(pybind11::cast(std::move(value)), get_completion_error(error));
            };
        }

        static std::function<void(const nlohmann::json &)> create_completion(pybind11::object completion);
        static std::function<void(bool)> create_input_completion(pybind11::object completion);
        static void translate_exception(std::exception_ptr error);
        static void run_application(const std::string &application_name);
        static void set_application_name(const std::string &application_name);
        static void shutdown_application();

    public:
        static void bind_module(pybind11::module_ &module);
};