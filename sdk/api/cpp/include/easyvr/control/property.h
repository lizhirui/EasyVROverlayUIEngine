#pragma once

#include "engine_interface_api.h"
#include "common/error.h"
#include "common/value.h"
#include "common/optional_type.h"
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
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace easyvr
{
    using std::current_exception;
    using std::equal_to;
    using std::exception_ptr;
    using std::get;
    using std::holds_alternative;
    using std::invoke;
    using std::invoke_result_t;
    using std::is_same_v;
    using std::list;
    using std::monostate;
    using std::move;
    using std::nullptr_t;
    using std::remove_cvref_t;
    using std::u32string;
    using std::u32string_view;
    using std::unordered_map;
    using std::variant;
    using std::vector;
    enum class tab_position_t;
    using property_error_list_t = vector<exception_ptr>;
    using property_value = variant<monostate, u32string, uint32_t, uint64_t, int32_t, int64_t, double, bool, vector<uint32_t>, vector<uint64_t>, vector<int32_t>, vector<int64_t>, vector<double>, vector<u32string>, list<uint32_t>, list<u32string>, font_t, rectangle_t, vec3_t, reference_object_t, tab_position_t, std::set<reference_object_type_t>>;

    template <typename callback_type>
    void set_property_value(property_error_list_t *error_list, callback_type callback)
    {
        try
        {
            callback();
        }
        catch(...)
        {
            if(error_list == nullptr)
            {
                throw;
            }

            error_list->push_back(current_exception());
        }
    }

    class property_container
    {
        private:
            unordered_map<u32string, property_value, u32string_hash, equal_to<>> value_list;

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
                    fail(error_key_t::property_type_mismatch, convert_u32str_to_str(u32string(key)));
                }

                return std::get<item_type>(value);
            }

            template <typename item_type>
            void insert(u32string key, item_type value)
            {
                insert(move(key), property_value(move(value)));
            }
    };

    template <typename object_type, typename getter_type>
    void get_registered_property(const object_type &object, property_container &result, u32string_view name, getter_type getter)
    {
        auto &&value = invoke(getter, object);
        using value_type = remove_cvref_t<decltype(value)>;

        if constexpr(IS_OPTIONAL_TYPE<value_type>)
        {
            result.insert(u32string(name), value ? property_value(*value) : property_value(monostate{}));
        }
        else
        {
            result.insert(u32string(name), value);
        }
    }

    template <typename object_type, typename getter_type, typename setter_type>
    void set_registered_property(object_type &object, const property_container &value_list, u32string_view name, getter_type, setter_type setter)
    {
        if constexpr(!is_same_v<remove_cvref_t<setter_type>, nullptr_t>)
        {
            if(value_list.contains(name))
            {
                using value_type = remove_cvref_t<invoke_result_t<getter_type, const object_type &>>;
                invoke(setter, object, value_list.get_property<value_type>(name));
            }
        }
    }
}