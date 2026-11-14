#pragma once

#include "easyvr/common/value.h"
#include "easyvr/control/property.h"
#include "easyvr/control/reference_object.h"
#include <pybind11/pybind11.h>

class python_property_binding
{
    private:
        static easyvr::property_value convert_value(const easyvr::property_value &value, const easyvr::property_value &expected);
        static easyvr::json convert_json_scalar(pybind11::handle value);
        static pybind11::object convert_json_scalar(const easyvr::json &value);

    public:
        static pybind11::object get_reference_value(const easyvr::reference_object_t &value);
        static easyvr::tab_position_t get_tab_position(pybind11::handle value);
        static easyvr::startup_position_t get_startup_position(pybind11::handle value);
        static easyvr::reference_object_t get_reference(pybind11::handle value);
        static pybind11::object encode_value(const easyvr::property_value &value);
        static easyvr::property_value decode_value(pybind11::handle value);
        static easyvr::property_container convert_property_container(const easyvr::property_container &value_list, const easyvr::property_container &schema);
        static easyvr::json convert_to_json(pybind11::handle value);
        static pybind11::object convert_from_json(const easyvr::json &value);
};