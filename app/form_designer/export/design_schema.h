#pragma once

#include "../designer_control_registry.h"
#include "../design_property_map.h"
#include <cstddef>
#include <map>
#include <string>

struct design_property_t
{
    size_t value_index = 0u;
    bool nullable = false;
    bool read_only = false;
    designer_value_type_t type = designer_value_type_t::text;
    designer_editor_type_t editor = designer_editor_type_t::text;
    std::u32string setter_name;
    designer_apply_phase_t phase = designer_apply_phase_t::before_children;
    designer_range_role_t range_role = designer_range_role_t::none;
    bool persisted = true;
    designer_property_role_t role = designer_property_role_t::none;
    std::string enum_type;
};

class design_schema
{
    private:
        static const designer_control_registry &get_registry();

    public:
        static const std::u32string &get_type_name(designer_node_type_t node_type);
        static const designer_control_registration_t &get_control_registration(const std::u32string &type);
        static const std::vector<designer_property_definition_t> &get_property_definition_list(const std::u32string &type);
        static const design_property_map &get_default_property_map(const std::u32string &type);
        static const std::u32string &get_property_name(const std::u32string &type, designer_property_role_t role);
        static const std::map<std::u32string, design_property_t> &get_property_definition_map(const std::u32string &type);
        static std::map<std::u32string, design_property_t> get_property_map(const std::u32string &type);
};