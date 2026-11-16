#pragma once

#include "easyvrui/common/value.h"
#include "easyvrui/control/property.h"
#include "easyvrui/control/reference_object.h"
#include <pybind11/pybind11.h>

class python_property_binding
{
    private:
        static easyvrui::json convert_json_scalar(pybind11::handle value);
        static pybind11::object convert_json_scalar(const easyvrui::json &value);

    public:
        static pybind11::object get_reference_value(const easyvrui::reference_object_t &value);
        static easyvrui::tab_position_t get_tab_position(pybind11::handle value);
        static easyvrui::startup_position_t get_startup_position(pybind11::handle value);
        static easyvrui::reference_object_t get_reference(pybind11::handle value);
        static pybind11::object encode_value(const easyvrui::property_value &value);
        static easyvrui::property_value decode_value(pybind11::handle value);
        static easyvrui::json convert_to_json(pybind11::handle value);
        static pybind11::object convert_from_json(const easyvrui::json &value);
};