#include "property.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include "common/value.h"
#include "common/u32string_hash.h"
#include "common/text_encoding.h"
#include "reference_object.h"
#include "geometry/vec3.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace easyvrui
{
    using namespace std;

    void property_container::raise_type_mismatch(u32string_view key, const source_location &location)
    {
        throw engine_error(error_key_t::property_type_mismatch, {convert_u32str_to_str(u32string(key))}, location);
    }

    bool property_container::contains(u32string_view key) const
    {
        return value_list.contains(key);
    }

    bool property_container::is_empty() const
    {
        return value_list.empty();
    }

    size_t property_container::get_size() const
    {
        return value_list.size();
    }

    const property_value &property_container::get_value(u32string_view key) const
    {
        auto found = value_list.find(key);

        if(found == value_list.end())
        {
            fail(error_key_t::unknown_property, convert_u32str_to_str(u32string(key)));
        }

        return found->second;
    }

    void property_container::insert(u32string key, property_value value)
    {
        auto [position, inserted] = value_list.emplace(move(key), move(value));

        if(!inserted)
        {
            fail(error_key_t::duplicate_property, convert_u32str_to_str(position->first));
        }
    }

    const unordered_map<u32string, property_value, u32string_hash, equal_to<>> &property_container::get_item_list() const
    {
        return value_list;
    }

    bool property_container::remove(u32string_view key)
    {
        auto found = value_list.find(key);

        if(found == value_list.end())
        {
            return false;
        }

        value_list.erase(found);
        return true;
    }
}