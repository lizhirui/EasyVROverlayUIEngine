#include "design_schema.h"
#include "../design_property_map.h"
#include "../designer_error.h"
#include <map>
#include <mutex>
#include <string>
#include <utility>

using namespace std;

const designer_control_registry &design_schema::get_registry()
{
    static const designer_control_registry REGISTRY;
    return REGISTRY;
}

const u32string &design_schema::get_type_name(designer_node_type_t node_type)
{
    return get_registry().get_type_name(node_type);
}

const vector<designer_property_definition_t> &design_schema::get_property_definition_list(const u32string &type)
{
    return get_registry().get_property_definition_list(type);
}

const designer_control_registration_t &design_schema::get_control_registration(const u32string &type)
{
    return get_registry().get_registration(type);
}

const design_property_map &design_schema::get_default_property_map(const u32string &type)
{
    return get_registry().get_default_property_map(type);
}

const u32string &design_schema::get_property_name(const u32string &type, designer_property_role_t role)
{
    return get_registry().get_property_name(type, role);
}

const map<u32string, design_property_t> &design_schema::get_property_definition_map(const u32string &type)
{
    static map<u32string, map<u32string, design_property_t>> property_cache;
    static mutex cache_mutex;
    scoped_lock lock(cache_mutex);
    auto found = property_cache.find(type);

    if(found == property_cache.end())
    {
        map<u32string, design_property_t> value;

        for(const auto &definition : get_registry().get_property_definition_list(type))
        {
            value.emplace(definition.name, design_property_t{definition.value_index, false, definition.read_only, definition.type, definition.editor, definition.setter_name, definition.phase, definition.range_role, definition.persisted, definition.role, definition.enum_type});
        }

        found = property_cache.emplace(type, move(value)).first;
    }

    return found->second;
}

map<u32string, design_property_t> design_schema::get_property_map(const u32string &type)
{
    return get_property_definition_map(type);
}