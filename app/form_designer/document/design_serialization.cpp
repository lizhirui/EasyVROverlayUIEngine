#include "design_serialization.h"
#include "../design_property_map.h"
#include <json.hpp>
#include "../application_support.h"
#include "../export/design_schema.h"
#include "../designer_error.h"
#include <easyvrui.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <list>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <variant>
#include <charconv>

using namespace std;
using namespace easyvrui;

nlohmann::json design_serialization::encode_property(const design_property_value_t &value)
{
    static constexpr array<const char *, 26u> TYPE_LIST{"null", "string", "uint32", "uint64", "int32", "int64", "double", "bool", "vector_uint32", "vector_uint64", "vector_int32", "vector_int64", "vector_double", "vector_string", "list_uint32", "list_string", "font", "rect", "vec3", "reference", "tab_position", "reference_set", "grid_selection_mode", "startup_position", "rich_text_list", "datetime"};
    static_assert(variant_size_v<design_property_value_t> == TYPE_LIST.size());
    auto raw = visit([](const auto &item) -> nlohmann::json
    {
        using value_type = decay_t<decltype(item)>;

        if constexpr(is_same_v<value_type, monostate>)
        {
            return nullptr;
        }
        else if constexpr(is_same_v<value_type, u32string>)
        {
            return form_designer_support::convert_u32str_to_str(item);
        }
        else if constexpr(is_same_v<value_type, optional<datetime_t>>)
        {
            if(!item)
            {
                return nullptr;
            }

            if(!item->is_valid())
            {
                throw designer_error(U"designer_datetime_value", "datetime.is_valid()");
            }

            return form_designer_support::convert_u32str_to_str(format_datetime(*item));
        }
        else if constexpr(is_same_v<value_type, double>)
        {
            if(!isfinite(item))
            {
                throw designer_error(U"designer_number", "isfinite(value)");
            }

            return item;
        }
        else if constexpr(is_arithmetic_v<value_type>)
        {
            return item;
        }
        else if constexpr(is_same_v<value_type, font_t>)
        {
            nlohmann::json face{{"family", form_designer_support::convert_u32str_to_str(item.family)}, {"size", item.size}, {"bold", item.bold}, {"italic", item.italic}};

            if(item.underline)
            {
                face["underline"] = true;
            }

            if(item.strikethrough)
            {
                face["strikethrough"] = true;
            }

            return face;
        }
        else if constexpr(is_same_v<value_type, vector<rich_text_t>>)
        {
            auto result = nlohmann::json::array();

            for(const auto &run : item)
            {
                auto face = nlohmann::json::object();

                auto set_optional = [](nlohmann::json &target, const char *key, const auto &value)
                {
                    if(value)
                    {
                        target[key] = *value;
                    }
                };

                if(run.font.family)
                {
                    face["family"] = form_designer_support::convert_u32str_to_str(*run.font.family);
                }

                set_optional(face, "size", run.font.size);
                set_optional(face, "bold", run.font.bold);
                set_optional(face, "italic", run.font.italic);
                set_optional(face, "underline", run.font.underline);
                set_optional(face, "strikethrough", run.font.strikethrough);
                nlohmann::json entry{{"text", form_designer_support::convert_u32str_to_str(run.text)}, {"font", move(face)}};
                set_optional(entry, "foreground_color", run.foreground_color);
                set_optional(entry, "background_color", run.background_color);
                result.push_back(move(entry));
            }

            return result;
        }
        else if constexpr(is_same_v<value_type, rectangle_t>)
        {
            return nlohmann::json{{"left", item.left}, {"top", item.top}, {"width", item.width}, {"height", item.height}};
        }
        else if constexpr(is_same_v<value_type, vec3_t>)
        {
            if((!isfinite(item.x) || !isfinite(item.y)) || !isfinite(item.z))
            {
                throw designer_error(U"designer_number", "isfinite(value)");
            }

            return nlohmann::json{{"x", item.x}, {"y", item.y}, {"z", item.z}};
        }
        else if constexpr(is_same_v<value_type, reference_object_t>)
        {
            return form_designer_support::convert_u32str_to_str(get_reference_object_name(item));
        }
        else if constexpr(is_same_v<value_type, tab_position_t>)
        {
            static constexpr array<const char *, 4u> POSITION_LIST{"top", "bottom", "left", "right"};
            size_t index = static_cast<size_t>(item);

            if(index >= POSITION_LIST.size())
            {
                throw designer_error(U"designer_enum", "enum_value_is_valid");
            }

            return POSITION_LIST[index];
        }
        else if constexpr(is_same_v<value_type, startup_position_t>)
        {
            if((item != startup_position_t::none) && (item != startup_position_t::center))
            {
                throw designer_error(U"designer_enum", "enum_value_is_valid");
            }

            return (item == startup_position_t::none) ? "none" : "center";
        }
        else if constexpr(is_same_v<value_type, grid_selection_mode_t>)
        {
            if((item != grid_selection_mode_t::cell) && (item != grid_selection_mode_t::row))
            {
                throw designer_error(U"designer_enum", "enum_value_is_valid");
            }

            return (item == grid_selection_mode_t::cell) ? "cell" : "row";
        }
        else
        {
            nlohmann::json result = nlohmann::json::array();

            for(const auto &entry : item)
            {
                using entry_type = decay_t<decltype(entry)>;

                if constexpr(is_same_v<entry_type, u32string>)
                {
                    result.push_back(form_designer_support::convert_u32str_to_str(entry));
                }
                else if constexpr(is_same_v<entry_type, reference_object_t>)
                {
                    result.push_back(form_designer_support::convert_u32str_to_str(get_reference_object_name(entry)));
                }
                else
                {
                    if constexpr(is_same_v<entry_type, double>)
                    {
                        if(!isfinite(entry))
                        {
                            throw designer_error(U"designer_number", "isfinite(value)");
                        }
                    }

                    result.push_back(entry);
                }
            }

            return result;
        }
    },
    value);
    return nlohmann::json{{"type", TYPE_LIST.at(value.index())}, {"value", move(raw)}};
}

u32string design_serialization::get_tracking_mode_error(const nlohmann::json &value)
{
    if(!value.is_array())
    {
        return U"designer_array";
    }

    static constexpr string_view MODE_LIST[]{"world", "body", "head", "left", "right"};
    set<ptrdiff_t> mode_set;
    bool ordered = true;

    for(const auto &item : value)
    {
        if(!item.is_string())
        {
            return U"designer_enum";
        }

        auto mode = ranges::find(MODE_LIST, string_view(item.get_ref<const string &>()));

        if(mode == ranges::end(MODE_LIST))
        {
            return U"designer_enum";
        }

        ptrdiff_t index = mode - ranges::begin(MODE_LIST);
        ordered = ordered && (mode_set.empty() || (index > (*mode_set.rbegin())));

        if(!mode_set.insert(index).second)
        {
            return U"designer_tracking_duplicate";
        }
    }

    return ordered ? u32string{} : u32string{U"designer_tracking_order"};
}

design_property_value_t design_serialization::decode_property(const nlohmann::json &value)
{
    string type = value.at("type").get<string>();
    const auto &raw = value.at("value");
    auto read_unsigned = [](const nlohmann::json &input) -> uint64_t
    {
        if(input.is_number_unsigned())
        {
            return input.get<uint64_t>();
        }

        if(input.is_number_integer() && (input.get<int64_t>() >= 0))
        {
            return static_cast<uint64_t>(input.get<int64_t>());
        }

        throw designer_error(U"designer_integer", "integer_value_is_in_range");
    };

    auto read_signed = [](const nlohmann::json &input) -> int64_t
    {
        if(input.is_number_unsigned())
        {
            uint64_t number = input.get<uint64_t>();

            if(number > static_cast<uint64_t>(numeric_limits<int64_t>::max()))
            {
                throw designer_error(U"designer_integer", "integer_value_is_in_range");
            }

            return static_cast<int64_t>(number);
        }

        if(input.is_number_integer())
        {
            return input.get<int64_t>();
        }

        throw designer_error(U"designer_integer", "integer_value_is_in_range");
    };

    auto read_vector = [&]<typename item_type>(const nlohmann::json &input)
    {
        if(!input.is_array())
        {
            throw designer_error(U"designer_array", "input.is_array()");
        }

        vector<item_type> result;

        for(const auto &entry : input)
        {
            if constexpr(is_same_v<item_type, u32string>)
            {
                result.push_back(form_designer_support::convert_str_to_u32str(entry.get<string>()));
            }
            else if constexpr(is_unsigned_v<item_type>)
            {
                uint64_t number = read_unsigned(entry);

                if(number > static_cast<uint64_t>(numeric_limits<item_type>::max()))
                {
                    throw designer_error(U"designer_integer", "integer_value_is_in_range");
                }

                result.push_back(static_cast<item_type>(number));
            }
            else if constexpr(is_integral_v<item_type>)
            {
                int64_t number = read_signed(entry);

                if((number < static_cast<int64_t>(numeric_limits<item_type>::min())) || (number > static_cast<int64_t>(numeric_limits<item_type>::max())))
                {
                    throw designer_error(U"designer_integer", "integer_value_is_in_range");
                }

                result.push_back(static_cast<item_type>(number));
            }
            else
            {
                result.push_back(entry.get<item_type>());
            }
        }

        return result;
    };

    design_property_value_t result;

    if(type == "null")
    {
        result = monostate{};
    }
    else if(type == "string")
    {
        result = form_designer_support::convert_str_to_u32str(raw.get<string>());
    }
    else if((type == "uint32") || (type == "uint64"))
    {
        uint64_t number = read_unsigned(raw);

        if(type == "uint32")
        {
            if(number > static_cast<uint64_t>(numeric_limits<uint32_t>::max()))
            {
                throw designer_error(U"designer_integer", "integer_value_is_in_range");
            }

            result = static_cast<uint32_t>(number);
        }
        else
        {
            result = number;
        }
    }
    else if((type == "int32") || (type == "int64"))
    {
        int64_t number = read_signed(raw);

        if(type == "int32")
        {
            if((number < static_cast<int64_t>(numeric_limits<int32_t>::min())) || (number > static_cast<int64_t>(numeric_limits<int32_t>::max())))
            {
                throw designer_error(U"designer_integer", "integer_value_is_in_range");
            }

            result = static_cast<int32_t>(number);
        }
        else
        {
            result = number;
        }
    }
    else if(type == "double")
    {
        result = raw.get<double>();
    }
    else if(type == "bool")
    {
        result = raw.get<bool>();
    }
    else if(type == "vector_uint32")
    {
        result = read_vector.operator()<uint32_t>(raw);
    }
    else if(type == "vector_uint64")
    {
        result = read_vector.operator()<uint64_t>(raw);
    }
    else if(type == "vector_int32")
    {
        result = read_vector.operator()<int32_t>(raw);
    }
    else if(type == "vector_int64")
    {
        result = read_vector.operator()<int64_t>(raw);
    }
    else if(type == "vector_double")
    {
        result = read_vector.operator()<double>(raw);
    }
    else if(type == "vector_string")
    {
        result = read_vector.operator()<u32string>(raw);
    }
    else if(type == "list_uint32")
    {
        auto item_list = read_vector.operator()<uint32_t>(raw);
        result = list<uint32_t>(item_list.begin(), item_list.end());
    }
    else if(type == "list_string")
    {
        auto item_list = read_vector.operator()<u32string>(raw);
        result = list<u32string>(item_list.begin(), item_list.end());
    }
    else if(type == "font")
    {
        result = font_t{form_designer_support::convert_str_to_u32str(raw.at("family").get<string>()), read_unsigned(raw.at("size")), raw.at("bold").get<bool>(), raw.at("italic").get<bool>(), raw.value("underline", false), raw.value("strikethrough", false)};
    }
    else if(type == "rich_text_list")
    {
        if(!raw.is_array())
        {
            throw designer_error(U"designer_array", "rich_text_list is an array");
        }

        vector<rich_text_t> run_list;

        for(const auto &entry : raw)
        {
            auto read_color = [&entry, &read_unsigned](const char *key) -> optional<uint32_t>
            {
                if(!entry.contains(key))
                {
                    return {};
                }

                uint64_t color = read_unsigned(entry.at(key));

                if(color > numeric_limits<uint32_t>::max())
                {
                    throw designer_error(U"designer_property_value", "rich text color fits uint32_t");
                }

                return static_cast<uint32_t>(color);
            };

            rich_text_t run;
            run.text = form_designer_support::convert_str_to_u32str(entry.at("text").get<string>());
            run.foreground_color = read_color("foreground_color");
            run.background_color = read_color("background_color");
            const auto &face = entry.at("font");

            if(!face.is_object())
            {
                throw designer_error(U"designer_property_type", "rich text font is an object");
            }

            if(face.contains("family"))
            {
                auto family = form_designer_support::convert_str_to_u32str(face.at("family").get<string>());

                if(family.empty() || (family.find(U'\0') != u32string::npos))
                {
                    throw designer_error(U"designer_font_value", "rich text font family is valid");
                }

                run.font.family = move(family);
            }

            if(face.contains("size"))
            {
                uint64_t size = read_unsigned(face.at("size"));

                if(size == 0u)
                {
                    throw designer_error(U"designer_font_value", "rich text font size is positive");
                }

                run.font.size = size;
            }

            auto read_boolean = [&face](const char *key) -> optional<bool>
            {
                return face.contains(key) ? optional<bool>{face.at(key).get<bool>()} : optional<bool>{};
            };

            run.font.bold = read_boolean("bold");
            run.font.italic = read_boolean("italic");
            run.font.underline = read_boolean("underline");
            run.font.strikethrough = read_boolean("strikethrough");
            run_list.push_back(move(run));
        }

        result = move(run_list);
    }
    else if(type == "rect")
    {
        result = rectangle_t{read_unsigned(raw.at("left")), read_unsigned(raw.at("top")), read_unsigned(raw.at("width")), read_unsigned(raw.at("height"))};
    }
    else if(type == "vec3")
    {
        result = vec3_t{raw.at("x").get<double>(), raw.at("y").get<double>(), raw.at("z").get<double>()};
    }
    else if(type == "reference")
    {
        result = parse_reference_object(form_designer_support::convert_str_to_u32str(raw.get<string>()));
    }
    else if(type == "tab_position")
    {
        string position = raw.get<string>();

        if(position == "top")
        {
            result = tab_position_t::top;
        }
        else if(position == "bottom")
        {
            result = tab_position_t::bottom;
        }
        else if(position == "left")
        {
            result = tab_position_t::left;
        }
        else if(position == "right")
        {
            result = tab_position_t::right;
        }
        else
        {
            throw designer_error(U"designer_enum", "enum_value_is_valid");
        }
    }
    else if(type == "grid_selection_mode")
    {
        string mode = raw.get<string>();

        if((mode != "cell") && (mode != "row"))
        {
            throw designer_error(U"designer_enum", "enum_value_is_valid");
        }

        result = (mode == "cell") ? grid_selection_mode_t::cell : grid_selection_mode_t::row;
    }
    else if(type == "startup_position")
    {
        string position = raw.get<string>();

        if((position != "none") && (position != "center"))
        {
            throw designer_error(U"designer_enum", "enum_value_is_valid");
        }

        result = (position == "none") ? startup_position_t::none : startup_position_t::center;
    }
    else if(type == "datetime")
    {
        optional<datetime_t> date;

        if(!raw.is_null())
        {
            if(!raw.is_string() || (raw.get_ref<const string &>().size() != 19u))
            {
                throw designer_error(U"designer_datetime_value", "datetime uses YYYY-MM-DD HH:MM:SS");
            }

            const auto &text = raw.get_ref<const string &>();

            auto read_field = [&text](size_t offset, size_t length)
            {
                int32_t field = 0;
                auto end = text.data() + (offset + length);
                auto parsed = from_chars(text.data() + offset, end, field);

                if(((parsed.ec != errc{}) || (parsed.ptr != end)) || (field < 0))
                {
                    throw designer_error(U"designer_datetime_value", "datetime field contains decimal digits");
                }

                return field;
            };

            date = datetime_t{read_field(0u, 4u), static_cast<uint8_t>(read_field(5u, 2u)), static_cast<uint8_t>(read_field(8u, 2u)), static_cast<uint8_t>(read_field(11u, 2u)), static_cast<uint8_t>(read_field(14u, 2u)), static_cast<uint8_t>(read_field(17u, 2u))};

            if(!date->is_valid() || (format_datetime(*date) != form_designer_support::convert_str_to_u32str(text)))
            {
                throw designer_error(U"designer_datetime_value", "datetime is valid and uses YYYY-MM-DD HH:MM:SS");
            }
        }

        result = date;
    }
    else if(type == "reference_set")
    {
        auto error = get_tracking_mode_error(raw);

        if(!error.empty())
        {
            throw designer_error(error, "reference modes are valid, unique and in canonical order");
        }

        set<reference_object_t> entry_set;

        for(const auto &entry : read_vector.operator()<u32string>(raw))
        {
            entry_set.insert(parse_reference_object(entry));
        }

        result = move(entry_set);
    }
    else
    {
        throw designer_error(U"designer_property_type", "property_type_is_supported");
    }

    auto encoded = encode_property(result);

    if(type == "font")
    {
        for(const auto *field : {"underline", "strikethrough"})
        {
            if(raw.contains(field) && (raw.at(field) == false))
            {
                encoded.at("value")[field] = false;
            }
        }
    }

    if(encoded != value)
    {
        throw designer_error(U"designer_property_value", "encode_property(result) == value");
    }

    return result;
}

nlohmann::json design_serialization::encode_tree_node_list(const vector<design_tree_node_t> &value)
{
    nlohmann::json result = nlohmann::json::array();

    for(const auto &node : value)
    {
        result.push_back(nlohmann::json{{"tag", form_designer_support::convert_u32str_to_str(node.tag)}, {"text", form_designer_support::convert_u32str_to_str(node.text)}, {"expanded", node.expanded}, {"node_list", encode_tree_node_list(node.child_list)}});
    }

    return result;
}

vector<design_tree_node_t> design_serialization::decode_tree_node_list(const nlohmann::json &value)
{
    if(!value.is_array())
    {
        throw designer_error(U"designer_collection", "node_list.is_array()");
    }

    vector<design_tree_node_t> result;

    for(const auto &entry : value)
    {
        if(!entry.is_object() || ((entry.size() != 4u) || (!entry.contains("tag") || (!entry.contains("text") || (!entry.contains("expanded") || !entry.contains("node_list"))))))
        {
            throw designer_error(U"designer_collection", "tree node defines tag, text, expanded and node_list");
        }

        result.push_back({form_designer_support::convert_str_to_u32str(entry.at("tag").get<string>()), form_designer_support::convert_str_to_u32str(entry.at("text").get<string>()), decode_tree_node_list(entry.at("node_list")), entry.at("expanded").get<bool>()});
    }

    return result;
}

nlohmann::json design_serialization::encode_button_list(const vector<design_toolbar_button_t> &value)
{
    nlohmann::json result = nlohmann::json::array();

    for(const auto &button : value)
    {
        result.push_back(nlohmann::json{{"name", form_designer_support::convert_u32str_to_str(button.name)}, {"icon", form_designer_support::convert_u32str_to_str(button.icon)}, {"separator", button.separator}, {"enabled", button.enabled}, {"tooltip_text", form_designer_support::convert_u32str_to_str(button.tooltip_text)}});
    }

    return result;
}

vector<design_toolbar_button_t> design_serialization::decode_button_list(const nlohmann::json &value)
{
    if(!value.is_array())
    {
        throw designer_error(U"designer_collection", "button_list.is_array()");
    }

    vector<design_toolbar_button_t> result;

    for(const auto &entry : value)
    {
        if((!entry.is_object() || (!entry.contains("name") || !entry.contains("icon"))) || ((!entry.contains("separator") || !entry.contains("enabled")) || !entry.contains("tooltip_text")))
        {
            throw designer_error(U"designer_collection", "toolbar button fields exist");
        }

        if((!entry.at("name").is_string() || !entry.at("icon").is_string()) || ((!entry.at("separator").is_boolean() || !entry.at("enabled").is_boolean()) || !entry.at("tooltip_text").is_string()))
        {
            throw designer_error(U"designer_collection", "toolbar button fields have native types");
        }

        result.push_back(design_toolbar_button_t{form_designer_support::convert_str_to_u32str(entry.at("name").get<string>()), form_designer_support::convert_str_to_u32str(entry.at("icon").get<string>()), entry.at("separator").get<bool>(), entry.at("enabled").get<bool>(), form_designer_support::convert_str_to_u32str(entry.at("tooltip_text").get<string>())});
    }

    return result;
}

nlohmann::json design_serialization::encode_column_list(const vector<grid_column_t> &value)
{
    nlohmann::json result = nlohmann::json::array();

    for(const auto &column : value)
    {
        result.push_back(nlohmann::json{{"text", form_designer_support::convert_u32str_to_str(column.text)}, {"width", column.width}, {"editable", column.editable}});
    }

    return result;
}

vector<grid_column_t> design_serialization::decode_column_list(const nlohmann::json &value)
{
    if(!value.is_array())
    {
        throw designer_error(U"designer_collection", "column_list.is_array()");
    }

    vector<grid_column_t> result;

    for(const auto &column : value)
    {
        if((!column.is_object() || !column.contains("text")) || (!column.contains("width") || !column.contains("editable")))
        {
            throw designer_error(U"designer_collection", "column fields exist");
        }

        if((!column.at("text").is_string() || !column.at("width").is_number_integer()) || !column.at("editable").is_boolean())
        {
            throw designer_error(U"designer_collection", "column fields have native types");
        }

        const auto &raw_width = column.at("width");

        if(!raw_width.is_number_unsigned() && (raw_width.get<int64_t>() <= int64_t{0}))
        {
            throw designer_error(U"designer_column_width", "width > 0");
        }

        uint64_t width = raw_width.is_number_unsigned() ? raw_width.get<uint64_t>() : static_cast<uint64_t>(raw_width.get<int64_t>());

        if((width == 0u) || (width > static_cast<uint64_t>(numeric_limits<int64_t>::max())))
        {
            throw designer_error(U"designer_column_width", "width is positive and representable");
        }

        result.push_back(grid_column_t{form_designer_support::convert_str_to_u32str(column.at("text").get<string>()), width, column.at("editable").get<bool>()});
    }

    return result;
}

nlohmann::json design_serialization::encode_row_list(const vector<vector<grid_value_t>> &value)
{
    nlohmann::json result = nlohmann::json::array();

    for(const auto &row : value)
    {
        nlohmann::json encoded = nlohmann::json::array();

        for(const auto &cell : row)
        {
            visit([&](const auto &item)
            {
                if constexpr(is_same_v<decay_t<decltype(item)>, u32string>)
                {
                    encoded.push_back(form_designer_support::convert_u32str_to_str(item));
                }
                else
                {
                    encoded.push_back(item);
                }
            },
            cell);
        }

        result.push_back(move(encoded));
    }

    return result;
}

vector<vector<grid_value_t>> design_serialization::decode_row_list(const nlohmann::json &value)
{
    if(!value.is_array())
    {
        throw designer_error(U"designer_collection", "row_list.is_array()");
    }

    vector<vector<grid_value_t>> result;

    for(const auto &row : value)
    {
        if(!row.is_array())
        {
            throw designer_error(U"designer_collection", "row.is_array()");
        }

        vector<grid_value_t> cell_list;

        for(const auto &cell : row)
        {
            if(cell.is_string())
            {
                cell_list.emplace_back(form_designer_support::convert_str_to_u32str(cell.get<string>()));
            }
            else if(cell.is_boolean())
            {
                cell_list.emplace_back(cell.get<bool>());
            }
            else if(cell.is_number_unsigned())
            {
                uint64_t number = cell.get<uint64_t>();

                if(number > static_cast<uint64_t>(numeric_limits<int64_t>::max()))
                {
                    throw designer_error(U"designer_property_type", "grid integer fits int64_t");
                }

                cell_list.emplace_back(static_cast<int64_t>(number));
            }
            else if(cell.is_number_integer())
            {
                cell_list.emplace_back(cell.get<int64_t>());
            }
            else if(cell.is_number_float() && isfinite(cell.get<double>()))
            {
                cell_list.emplace_back(cell.get<double>());
            }
            else
            {
                throw designer_error(U"designer_property_type", "grid value is text, bool, int64_t or finite double");
            }
        }

        result.push_back(move(cell_list));
    }

    return result;
}

void design_serialization::validate_property_map(const design_node_t &node)
{
    const auto &definition_map = design_schema::get_property_definition_map(node.type);

    for(const auto &[name, value] : node.property_map.get_item_list())
    {
        auto definition = definition_map.find(name);

        if((((definition == definition_map.end()) || definition->second.read_only) || !definition->second.persisted) || definition->second.setter_name.empty())
        {
            throw designer_error(U"designer_property", "stored property is explicitly registered and writable");
        }

        if(value.index() != definition->second.value_index)
        {
            throw designer_error(U"designer_property_type", "stored property has its declared Designer type");
        }

        encode_property(value);
    }
}

nlohmann::json design_serialization::encode_node(const design_node_t &node)
{
    validate_property_map(node);
    nlohmann::json property_map = nlohmann::json::object();

    for(const auto &[name, value] : node.property_map.get_item_list())
    {
        property_map[form_designer_support::convert_u32str_to_str(name)] = encode_property(value);
    }

    nlohmann::json child_list = nlohmann::json::array();

    for(const auto &child : node.child_list)
    {
        child_list.push_back(encode_node(child));
    }

    nlohmann::json result{{"key", node.key}, {"type", form_designer_support::convert_u32str_to_str(node.type)}, {"name", form_designer_support::convert_u32str_to_str(node.name)}, {"property_map", move(property_map)}, {"collection_name", form_designer_support::convert_u32str_to_str(node.collection_name)}, {"child_list", move(child_list)}};

    if(design_schema::get_control_registration(node.type).content_type == designer_content_type_t::tree)
    {
        result["node_list"] = encode_tree_node_list(node.node_list);
    }

    if(design_schema::get_control_registration(node.type).content_type == designer_content_type_t::toolbar)
    {
        result["button_list"] = encode_button_list(node.button_list);
    }

    if(design_schema::get_control_registration(node.type).content_type == designer_content_type_t::table)
    {
        result["column_list"] = encode_column_list(node.column_list);
        result[design_schema::get_control_registration(node.type).text_cell_only ? "item_list" : "row_list"] = encode_row_list(node.row_list);
    }

    return result;
}

design_node_t design_serialization::decode_node(const nlohmann::json &value, size_t depth)
{
    static const std::set<std::string> FIELD_NAME_SET{"key", "type", "name", "property_map", "collection_name", "child_list", "node_list", "button_list", "column_list", "row_list", "item_list"};

    if(!value.is_object())
    {
        throw designer_error(U"designer_format", "design node is an object");
    }

    for(auto entry = value.begin();entry != value.end();entry++)
    {
        if(!FIELD_NAME_SET.contains(entry.key()))
        {
            throw designer_error(U"designer_format", "design node field is explicitly supported");
        }
    }

    design_node_t result;
    result.key = get<uint64_t>(decode_property(nlohmann::json{{"type", "uint64"}, {"value", value.at("key")}}));
    result.type = form_designer_support::convert_str_to_u32str(value.at("type").get<string>());
    result.name = form_designer_support::convert_str_to_u32str(value.at("name").get<string>());
    result.collection_name = form_designer_support::convert_str_to_u32str(value.at("collection_name").get<string>());

    if(value.contains("node_list"))
    {
        if(design_schema::get_control_registration(result.type).content_type != designer_content_type_t::tree)
        {
            throw designer_error(U"designer_type", "node_list belongs to treeview");
        }

        result.node_list = decode_tree_node_list(value.at("node_list"));
    }

    if(value.contains("button_list"))
    {
        if(design_schema::get_control_registration(result.type).content_type != designer_content_type_t::toolbar)
        {
            throw designer_error(U"designer_type", "button_list belongs to toolbar");
        }

        result.button_list = decode_button_list(value.at("button_list"));
    }

    if(value.contains("column_list") || (value.contains("row_list") || value.contains("item_list")))
    {
        if(design_schema::get_control_registration(result.type).content_type != designer_content_type_t::table)
        {
            throw designer_error(U"designer_type", "table data belongs to grid or listview");
        }

        result.column_list = decode_column_list(value.at("column_list"));
        bool text_only = design_schema::get_control_registration(result.type).text_cell_only;

        if(value.contains(text_only ? "row_list" : "item_list"))
        {
            throw designer_error(U"designer_collection", "table content uses its declared collection");
        }

        result.row_list = decode_row_list(value.at(text_only ? "item_list" : "row_list"));
    }

    const auto &property_map = value.at("property_map");
    const auto &child_list = value.at("child_list");

    if(!property_map.is_object() || !child_list.is_array())
    {
        throw designer_error(U"designer_tree", "property_map.is_object() && child_list.is_array()");
    }

    for(auto entry = property_map.begin();entry != property_map.end();entry++)
    {
        result.property_map.insert(form_designer_support::convert_str_to_u32str(entry.key()), decode_property(entry.value()));
    }

    validate_property_map(result);

    for(const auto &child : child_list)
    {
        result.child_list.push_back(decode_node(child, depth + size_t{1u}));
    }

    return result;
}

void design_serialization::append_json(string &result, const nlohmann::json &value, size_t depth)
{
    static constexpr size_t INDENT_WIDTH = 4u;

    if((!value.is_object() && !value.is_array()) || value.empty())
    {
        result += value.dump(-1, ' ', false, nlohmann::json::error_handler_t::strict);
        return;
    }

    bool object = value.is_object();
    result += object ? "{\n" : "[\n";
    size_t index = 0u;

    for(auto entry = value.begin();entry != value.end();entry++)
    {
        result.append((depth + size_t{1u}) * INDENT_WIDTH, ' ');

        if(object)
        {
            result += nlohmann::json(entry.key()).dump(-1, ' ', false, nlohmann::json::error_handler_t::strict);
            result += ':';

            if((entry.value().is_object() || entry.value().is_array()) && !entry.value().empty())
            {
                result += '\n';
                result.append((depth + size_t{1u}) * INDENT_WIDTH, ' ');
            }
            else
            {
                result += ' ';
            }
        }

        append_json(result, entry.value(), depth + size_t{1u});
        index++;

        if(index < value.size())
        {
            result += ',';
        }

        result += '\n';
    }

    result.append(depth * INDENT_WIDTH, ' ');
    result += object ? '}' : ']';
}

string design_serialization::format_json(const nlohmann::json &value)
{
    string result;
    append_json(result, value, 0u);
    return result;
}