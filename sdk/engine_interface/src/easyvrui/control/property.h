#pragma once

#include "engine_interface_api.h"
#include "common/error.h"
#include "common/value.h"
#include "common/u32string_hash.h"
#include "reference_object.h"
#include "geometry/vec3.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <optional>
#include <set>
#include <source_location>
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
    using std::equal_to;
    using std::get;
    using std::holds_alternative;
    using std::list;
    using std::monostate;
    using std::move;
    using std::u32string;
    using std::u32string_view;
    using std::unordered_map;
    using std::variant;
    using std::vector;
    enum class tab_position_t;
    enum class grid_selection_mode_t;
    enum class startup_position_t;
    using property_value = variant<monostate, u32string, uint32_t, uint64_t, int32_t, int64_t, double, bool, vector<uint32_t>, vector<uint64_t>, vector<int32_t>, vector<int64_t>, vector<double>, vector<u32string>, list<uint32_t>, list<u32string>, font_t, rectangle_t, vec3_t, reference_object_t, tab_position_t, std::set<reference_object_type_t>, grid_selection_mode_t, startup_position_t>;

    class property_container
    {
        private:
            unordered_map<u32string, property_value, u32string_hash, equal_to<>> value_list;

            [[noreturn]] ENGINE_INTERFACE_API static void raise_type_mismatch(u32string_view key, const std::source_location &location);

        public:
            ENGINE_INTERFACE_API bool contains(u32string_view key) const;
            ENGINE_INTERFACE_API bool is_empty() const;
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API const property_value &get_value(u32string_view key) const;
            ENGINE_INTERFACE_API void insert(u32string key, property_value value);
            ENGINE_INTERFACE_API const unordered_map<u32string, property_value, u32string_hash, equal_to<>> &get_item_list() const;
            ENGINE_INTERFACE_API bool remove(u32string_view key);

            template <typename item_type>
            const item_type &get_property(u32string_view key) const
            {
                const auto &value = get_value(key);

                if(!holds_alternative<item_type>(value))
                {
                    raise_type_mismatch(key, std::source_location::current());
                }

                return std::get<item_type>(value);
            }

            template <typename item_type>
            void insert(u32string key, item_type value)
            {
                insert(move(key), property_value(move(value)));
            }
    };
}