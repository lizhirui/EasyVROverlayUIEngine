#pragma once

#include "easyvrui/common/value.h"
#include <json.hpp>
#include "easyvrui/control/grid.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/window.h"
#include "easyvrui/geometry/vec3.h"
#include "easyvrui/control/reference_object.h"
#include <pybind11/pybind11.h>
#include <cstdint>
#include <list>
#include <set>
#include <string>
#include <variant>
#include <vector>

using python_property_value_t = std::variant<std::monostate, std::u32string, uint32_t, uint64_t, int32_t, int64_t, double, bool, std::vector<uint32_t>, std::vector<uint64_t>, std::vector<int32_t>, std::vector<int64_t>, std::vector<double>, std::vector<std::u32string>, std::list<uint32_t>, std::list<std::u32string>, easyvrui::font_t, easyvrui::rectangle_t, easyvrui::vec3_t, easyvrui::reference_object_t, easyvrui::tab_position_t, std::set<easyvrui::reference_object_type_t>, easyvrui::grid_selection_mode_t, easyvrui::startup_position_t>;

class python_property_binding
{
    private:
        static nlohmann::json convert_json_scalar(pybind11::handle value);
        static pybind11::object convert_json_scalar(const nlohmann::json &value);

    public:
        static pybind11::object get_reference_value(const easyvrui::reference_object_t &value);
        static easyvrui::tab_position_t get_tab_position(pybind11::handle value);
        static easyvrui::startup_position_t get_startup_position(pybind11::handle value);
        static easyvrui::reference_object_t get_reference(pybind11::handle value);
        static pybind11::object encode_value(const python_property_value_t &value);
        static python_property_value_t decode_value(pybind11::handle value);
        static nlohmann::json convert_to_json(pybind11::handle value);
        static pybind11::object convert_from_json(const nlohmann::json &value);
};