#include "design_property_map.h"
#include "application_support.h"
#include <cstddef>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>

using namespace std;
using namespace easyvrui;

void design_property_map::report_type_mismatch(u32string_view key, const source_location &location)
{
    throw engine_error(error_key_t::property_type_mismatch, {form_designer_support::convert_u32str_to_str(u32string(key))}, location);
}

bool design_property_map::contains(u32string_view key) const
{
    return value_map.contains(key);
}

bool design_property_map::is_empty() const
{
    return value_map.empty();
}

size_t design_property_map::get_size() const
{
    return value_map.size();
}

const design_property_value_t &design_property_map::get_value(u32string_view key) const
{
    auto found = value_map.find(key);

    if(found == value_map.end())
    {
        throw engine_error(error_key_t::unknown_property, {form_designer_support::convert_u32str_to_str(u32string(key))});
    }

    return found->second;
}

void design_property_map::insert(u32string key, design_property_value_t value)
{
    auto [position, inserted] = value_map.emplace(move(key), move(value));

    if(!inserted)
    {
        throw engine_error(error_key_t::duplicate_property, {form_designer_support::convert_u32str_to_str(position->first)});
    }
}

const design_property_map::map_type &design_property_map::get_item_list() const
{
    return value_map;
}

bool design_property_map::remove(u32string_view key)
{
    auto found = value_map.find(key);

    if(found == value_map.end())
    {
        return false;
    }

    value_map.erase(found);
    return true;
}