#include "serialization/property_encode.h"
#include "easyvrui/internal/value_support.h"
#include "control/tabcontrol.h"
#include "control/grid.h"
#include "control/window.h"
#include "serialization/protocol_key.h"
#include <json.hpp>
#include <magic_enum/magic_enum.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <list>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include <set>

namespace easyvrui
{
    using namespace std;

    static constexpr size_t VEC3_COMPONENT_COUNT = 3u;
    static constexpr array<pair<u32string_view, string_view>, 6u> PROPERTY_WIRE_NAME_TABLE{{{U"item_list", "items"}, {U"control_list", "controls"}, {U"page_list", "tabpages"}, {U"tracking_mode_set", "tracking_modes"}, {U"candidate_list", "candidates"}, {U"step_count", "steps"}}};

    static json encode_font_property(const font_t &value)
    {
        return {{"family", convert_u32str_to_str(value.family)}, {"size", value.size}, {"bold", value.bold}, {"italic", value.italic}};
    }

    static uint64_t decode_unsigned_property(const json &value, const string &key)
    {
        REQUIRE(value.is_number_unsigned() || (value.is_number_integer() && (value.get<int64_t>() >= int64_t{})), error_key_t::unsigned_integer_required, key);
        return value.get<uint64_t>();
    }

    vector<provider_info_t> decode_input_provider_list(const json &value)
    {
        REQUIRE(value.is_array(), error_key_t::property_type_mismatch);
        vector<provider_info_t> result;
        result.reserve(value.size());

        for(const auto &item : value)
        {
            REQUIRE(item.is_object(), error_key_t::property_type_mismatch);
            provider_info_t info;
            info.id = decode_unsigned_property(item.at(get_common_key(common_key_t::id)), "id");
            info.name = convert_str_to_u32str(item.at(get_common_key(common_key_t::name)).get<string>());
            auto role = parse_provider_role_key(item.at(get_request_key(request_key_t::role)).get_ref<const string &>());
            REQUIRE(role.has_value(), error_key_t::invalid_input_provider_role);
            info.role = (role == provider_role_key_t::layout) ? input_role_t::layout : input_role_t::ime;
            info.language = (info.role == input_role_t::ime) ? convert_str_to_u32str(item.value(get_common_key(common_key_t::language), string("en"))) : u32string{};
            auto state = magic_enum::enum_cast<input_provider_state_t>(item.at(get_common_key(common_key_t::state)).get_ref<const string &>());
            REQUIRE(state.has_value(), error_key_t::property_type_mismatch);
            info.state = *state;
            info.configured = item.at(get_common_key(common_key_t::configured)).get<bool>();
            info.active = item.at(get_common_key(common_key_t::active)).get<bool>();
            info.default_provider = item.value(get_request_key(request_key_t::default_provider), false);
            uint64_t process_id = decode_unsigned_property(item.at(get_common_key(common_key_t::process_id)), "process_id");
            REQUIRE(process_id <= static_cast<uint64_t>(numeric_limits<uint32_t>::max()), error_key_t::property_type_mismatch);
            info.process_id = static_cast<uint32_t>(process_id);
            info.error = item.at(get_response_key(response_key_t::error)).get<string>();
            result.push_back(std::move(info));
        }

        return result;
    }

    static property_value decode_event_property(const json &value)
    {
        if(value.is_null())
        {
            return monostate{};
        }

        if(value.is_boolean())
        {
            return value.get<bool>();
        }

        if(value.is_number_unsigned())
        {
            return value.get<uint64_t>();
        }

        if(value.is_number_integer())
        {
            return value.get<int64_t>();
        }

        if(value.is_number_float())
        {
            return value.get<double>();
        }

        if(value.is_string())
        {
            return convert_str_to_u32str(value.get<string>());
        }

        if(value.is_array())
        {
            if(all_of(value.begin(), value.end(), [](const json &item)
            {
                return item.is_string();

            }))
            {
                vector<u32string> result;

                for(const auto &item : value)
                {
                    result.push_back(convert_str_to_u32str(item.get<string>()));
                }

                return result;
            }

            if(all_of(value.begin(), value.end(), [](const json &item)
            {
                return item.is_number_unsigned();

            }))
            {
                return value.get<vector<uint64_t>>();
            }

            if(all_of(value.begin(), value.end(), [](const json &item)
            {
                return item.is_number_integer();

            }))
            {
                return value.get<vector<int64_t>>();
            }

            if(all_of(value.begin(), value.end(), [](const json &item)
            {
                return item.is_number();

            }))
            {
                return value.get<vector<double>>();
            }
        }

        return monostate{};
    }

    json encode_vec3(const vec3_t &value)
    {
        return json::array({value.x, value.y, value.z});
    }

    vec3_t decode_vec3(const json &value, const u32string &key)
    {
        string field = convert_u32str_to_str(key);
        REQUIRE(value.is_array() && (value.size() == VEC3_COMPONENT_COUNT), error_key_t::three_component_required, field);
        return {read_number(value[0u], field + " x"), read_number(value[1u], field + " y"), read_number(value[2u], field + " z")};
    }

    static string encode_tab_position_property(tab_position_t value)
    {
        switch(value)
        {
            case tab_position_t::top:
            {
                return "top";
            }

            case tab_position_t::bottom:
            {
                return "bottom";
            }

            case tab_position_t::left:
            {
                return "left";
            }

            case tab_position_t::right:
            {
                return "right";
            }
        }

        return {};
    }

    json encode_property_value(const property_value &value)
    {
        return visit([](const auto &item) -> json
        {
            using item_type = decay_t<decltype(item)>;

            if constexpr(is_same_v<item_type, monostate>)
            {
                return nullptr;
            }
            else if constexpr(is_same_v<item_type, font_t>)
            {
                return encode_font_property(item);
            }
            else if constexpr(is_same_v<item_type, u32string>)
            {
                return convert_u32str_to_str(item);
            }
            else if constexpr(is_same_v<item_type, vector<u32string>>)
            {
                json result = json::array();

                for(const auto &entry : item)
                {
                    result.push_back(convert_u32str_to_str(entry));
                }

                return result;
            }
            else if constexpr(is_same_v<item_type, rectangle_t>)
            {
                return json::array({item.left, item.top, item.width, item.height});
            }
            else if constexpr(is_same_v<item_type, vec3_t>)
            {
                return encode_vec3(item);
            }
            else if constexpr(is_same_v<item_type, reference_object_t>)
            {
                return json(convert_u32str_to_str(get_reference_object_type_name(item.type)));
            }
            else if constexpr(is_same_v<item_type, set<reference_object_type_t>>)
            {
                json result = json::array();

                for(auto mode : {reference_object_type_t::world, reference_object_type_t::body, reference_object_type_t::left, reference_object_type_t::right, reference_object_type_t::head})
                {
                    if(item.contains(mode))
                    {
                        result.push_back(convert_u32str_to_str(get_reference_object_type_name(mode)));
                    }
                }

                return result;
            }
            else if constexpr(is_same_v<item_type, tab_position_t>)
            {
                return encode_tab_position_property(item);
            }
            else if constexpr(is_same_v<item_type, startup_position_t>)
            {
                auto name = magic_enum::enum_name(item);
                REQUIRE(!name.empty(), error_key_t::property_type_mismatch, "startup_position");
                return string(name);
            }
            else if constexpr(is_same_v<item_type, grid_selection_mode_t>)
            {
                REQUIRE((item == grid_selection_mode_t::cell) || (item == grid_selection_mode_t::row), error_key_t::property_type_mismatch, "selection_mode");
                return (item == grid_selection_mode_t::cell) ? "cell" : "row";
            }
            else
            {
                return item;
            }
        },
        value);
    }

    string encode_wire_property_name(u32string_view name)
    {
        for(const auto &[property_name, wire_name] : PROPERTY_WIRE_NAME_TABLE)
        {
            if(name == property_name)
            {
                return string(wire_name);
            }
        }

        return convert_u32str_to_str(u32string(name));
    }

    u32string decode_wire_property_name(string_view name)
    {
        for(const auto &[property_name, wire_name] : PROPERTY_WIRE_NAME_TABLE)
        {
            if(name == wire_name)
            {
                return u32string(property_name);
            }
        }

        return convert_str_to_u32str(string(name));
    }

    json encode_property_container(const property_container &property_table)
    {
        json result = json::object();

        for(const auto &[key, value] : property_table.get_item_list())
        {
            result[convert_u32str_to_str(key)] = encode_property_value(value);
        }

        return result;
    }

    property_container decode_event_property_container(const json &value)
    {
        REQUIRE(value.is_object(), error_key_t::event_data_object_required);
        property_container result;

        for(const auto &[key, item] : value.items())
        {
            result.insert(convert_str_to_u32str(key), decode_event_property(item));
        }

        return result;
    }
}