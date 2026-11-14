#pragma once

#include "easyvr/control/property.h"
#include <map>
#include <set>
#include <string>

struct design_property_t
{
    size_t value_index = 0u;
    bool nullable = false;
    bool read_only = false;
};

class design_schema
{
    private:
        class implementation;

    public:
        static std::map<std::u32string, design_property_t> get_property_map(const std::u32string &type);
        static std::set<std::u32string> get_event_set(const std::u32string &type);
};