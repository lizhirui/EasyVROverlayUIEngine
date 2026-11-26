#include "design_exporter.h"
#include "../design_property_map.h"
#include "../application_support.h"
#include "design_schema.h"
#include "../driver/design_file.h"
#include "../document/design_serialization.h"
#include "../designer_error.h"
#include <easyvrui.h>
#include <json.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <type_traits>
#include <variant>
#include <vector>

using namespace std;
using namespace easyvrui;

class design_exporter::implementation
{
    private:
        struct button_t
        {
            const design_toolbar_button_t *button = nullptr;
            string variable;
            vector<uint8_t> image_data;
            string image_relative;
        };

        struct node_t
        {
            const design_node_t *node = nullptr;
            uint64_t parent = 0u;
            string variable;
            u32string type;
            map<u32string, design_property_t> schema;
            vector<grid_column_t> column_list;
            nlohmann::json row_list = nlohmann::json::array();
            nlohmann::json tree_list = nlohmann::json::array();
            vector<button_t> button_list;
            vector<uint8_t> image_data;
            string image_relative;
        };

        designer_control_registry registry;
        const design_document &document;
        const design_export_option_t &option;
        vector<node_t> node_list;
        map<uint64_t, string> variable_map;
        set<string> member_name_set;
        string class_name;
        string file_stem;
        string base_name;
        string base_file_stem;
        static constexpr char MAIN_ENTRY_NAME[] = "main";
        static constexpr string_view UI_SUFFIX = "_ui";
        design_export_result_t output;

        static bool is_reserved_identifier(const string &value)
        {
            static const set<string> RESERVED{"alignas", "alignof", "and", "and_eq", "as", "asm", "assert", "async", "auto", "await", "bitand", "bitor", "bool", "break", "case", "catch", "char", "char16_t", "char32_t", "char8_t", "class", "co_await", "co_return", "co_yield", "compl", "concept", "const", "const_cast", "consteval", "constexpr", "constinit", "continue", "decltype", "def", "default", "del", "delete", "do", "double", "dynamic_cast", "elif", "else", "enum", "except", "explicit", "export", "extern", "false", "finally", "float", "for", "friend", "from", "global", "goto", "if", "import", "in", "inline", "int", "is", "lambda", "long", "match", "mutable", "namespace", "new", "noexcept", "none", "nonlocal", "not", "not_eq", "nullptr", "operator", "or", "or_eq", "pass", "private", "protected", "public", "raise", "register", "reinterpret_cast", "requires", "return", "self", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "super", "switch", "template", "this", "thread_local", "throw", "true", "try", "type", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while", "with", "xor", "xor_eq", "yield"};
            return RESERVED.contains(value);
        }

        static string get_identifier(const u32string &name)
        {
            ostringstream output;

            for(char32_t character : name)
            {
                if((((character >= U'a') && (character <= U'z')) || ((character >= U'0') && (character <= U'9'))) || (character == U'_'))
                {
                    output << static_cast<char>(character);
                }
                else if((character >= U'A') && (character <= U'Z'))
                {
                    output << static_cast<char>((character - U'A') + U'a');
                }
                else
                {
                    ((((output << "_u") << hex) << static_cast<uint32_t>(character)) << dec) << '_';
                }
            }

            string value;

            for(char character : output.str())
            {
                if((character != '_') || (!value.empty() && (value.back() != '_')))
                {
                    value += character;
                }
            }

            while(!value.empty() && (value.back() == '_'))
            {
                value.pop_back();
            }

            if(value.empty())
            {
                value = "form_window";
            }
            else if((isdigit(static_cast<uint8_t>(value.front())) || is_reserved_identifier(value)) || (value == MAIN_ENTRY_NAME))
            {
                value = "form_" + value;
            }

            return value;
        }

        string get_member_name(const u32string &name) const
        {
            string value = form_designer_support::convert_u32str_to_str(name);
            static const set<string> RESERVED_MEMBER{"activate", "begin_invoke", "capture_pointer", "close", "dispose", "focus", "get_control_list", "get_disposed", "get_id", "get_name", "get_parent", "get_type", "hide", "invalidate", "is_focusable", "process_input", "release_pointer", "render", "render_overlay", "show", "show_dialog"};
            static const set<string> RESERVED_PROPERTY{"absolute_rectangle", "active_item_list", "closed", "control_list", "disposed", "focused", "id", "loaded", "owning_window", "parent", "physical_height", "physical_width", "world_transform"};

            bool valid_character = !value.empty() && ranges::all_of(value, [](char character)
            {
                return (((character >= 'a') && (character <= 'z')) || ((character >= '0') && (character <= '9'))) || (character == '_');
            });

            if(((!valid_character || ((value.front() >= '0') && (value.front() <= '9'))) || ((is_reserved_identifier(value) || RESERVED_MEMBER.contains(value)) || RESERVED_PROPERTY.contains(value))) || (((value == base_name) || (value == class_name)) || (value.starts_with("on_") || (value.find("__") != string::npos))))
            {
                throw designer_error(U"designer_name", ("export_member_name_is_a_valid_unreserved_identifier: " + value));
            }

            for(const auto &definition : registry.get_property_definition_list(document.get_root().type))
            {
                string property_name = form_designer_support::convert_u32str_to_str(definition.name);

                if(((value == property_name) || (value == ("get_" + property_name))) || (value == ("set_" + property_name)))
                {
                    throw designer_error(U"designer_name", "export_member_name_does_not_hide_a_window_property");
                }
            }

            return value;
        }

        static string quote(const u32string &text, bool cpp, bool wrap_string = true)
        {
            ostringstream output;
            output << (cpp ? (wrap_string ? "std::u32string{U\"" : "U\"") : "\"");
            bool octal_escape = false;

            for(char32_t character : text)
            {
                if(((cpp && octal_escape) && (character >= U'0')) && (character <= U'9'))
                {
                    output << "\" U\"";
                }

                octal_escape = cpp && ((character < 32u) || (character == 127u));

                if((character == U'\\') || (character == U'"'))
                {
                    (output << '\\') << static_cast<char>(character);
                }
                else if((character >= 32u) && (character < 127u))
                {
                    output << static_cast<char>(character);
                }
                else if(character < 128u)
                {
                    if(cpp)
                    {
                        (((((output << '\\') << oct) << setw(3)) << setfill('0')) << static_cast<uint32_t>(character)) << dec;
                    }
                    else
                    {
                        (((((output << "\\x") << hex) << setw(2)) << setfill('0')) << static_cast<uint32_t>(character)) << dec;
                    }
                }
                else
                {
                    (((((output << "\\U") << hex) << setw(8)) << setfill('0')) << static_cast<uint32_t>(character)) << dec;
                }
            }

            output << '"';

            if(cpp && wrap_string)
            {
                ((output << ", std::size_t{") << text.size()) << "u}}";
            }

            return output.str();
        }

        static string quote_utf8(const string &text, bool cpp)
        {
            return quote(form_designer_support::convert_str_to_u32str(text), cpp);
        }

        static string quote_path(const string &text)
        {
            return ("std::filesystem::path(" + quote_utf8(text, true)) + ")";
        }

        string get_object(uint64_t key, bool cpp) const
        {
            if(key == document.get_root().key)
            {
                return cpp ? "this" : "self";
            }

            auto found = variable_map.find(key);

            if(found == variable_map.end())
            {
                throw designer_error(U"designer_export_reference", "variable_map.contains(key)");
            }

            return cpp ? ("this->" + found->second) : ("self." + found->second);
        }

        string render_value(const nlohmann::json &encoded, bool cpp) const
        {
            string type = encoded.at("type").get<string>();
            const auto &raw = encoded.at("value");

            if(type == "null")
            {
                return cpp ? "std::nullopt" : "None";
            }

            if(type == "datetime")
            {
                if(raw.is_null())
                {
                    return cpp ? "std::nullopt" : "None";
                }

                if(!cpp)
                {
                    return ("_datetime.fromisoformat(" + quote_utf8(raw.get<string>(), false)) + ")";
                }

                auto date = get<optional<easyvrui::datetime_t>>(design_serialization::decode_property(encoded));
                return format("easyvrui::datetime_t{{{}, {}u, {}u, {}u, {}u, {}u}}", date->year, date->month, date->day, date->hour, date->minute, date->second);
            }

            if(type == "string")
            {
                return quote_utf8(raw.get<string>(), cpp);
            }

            if(type == "bool")
            {
                return raw.get<bool>() ? (cpp ? "true" : "True") : (cpp ? "false" : "False");
            }

            if((type == "uint32") || (type == "uint64"))
            {
                return cpp ? (((type + "_t{") + raw.dump()) + ((type == "uint32") ? "u}" : "ull}")) : raw.dump();
            }

            if((type == "int32") || (type == "int64"))
            {
                if((cpp && (type == "int64")) && (raw.get<int64_t>() == numeric_limits<int64_t>::min()))
                {
                    return "std::numeric_limits<int64_t>::min()";
                }

                return cpp ? (((type + "_t{") + raw.dump()) + "ll}") : raw.dump();
            }

            if(type == "double")
            {
                return raw.dump();
            }

            if(type == "font")
            {
                string family = quote_utf8(raw.at("family").get<string>(), cpp);
                string bold = raw.at("bold").get<bool>() ? (cpp ? "true" : "True") : (cpp ? "false" : "False");
                string italic = raw.at("italic").get<bool>() ? (cpp ? "true" : "True") : (cpp ? "false" : "False");
                auto result = (((((((cpp ? "easyvrui::font_t{" : "easyvrui.font(") + family) + ", ") + raw.at("size").dump()) + (cpp ? "ull, " : ", ")) + bold) + ", ") + italic;

                if(raw.value("underline", false) || raw.value("strikethrough", false))
                {
                    for(const auto *field : {"underline", "strikethrough"})
                    {
                        result += ", ";
                        result += raw.value(field, false) ? (cpp ? "true" : "True") : (cpp ? "false" : "False");
                    }
                }

                return result + (cpp ? "}" : ")");
            }

            if(type == "rich_text_list")
            {
                string result = cpp ? "std::vector<easyvrui::rich_text_t>{" : "[";

                for(size_t index = 0u;index < raw.size();index++)
                {
                    const auto &run = raw[index];

                    if(index != 0u)
                    {
                        result += ", ";
                    }

                    auto get_optional = [cpp](const nlohmann::json &owner, const char *key, bool wide_number = false)
                    {
                        auto field = owner.find(key);

                        if(field == owner.end())
                        {
                            return string(cpp ? "std::nullopt" : "None");
                        }

                        if(field->is_string())
                        {
                            return quote_utf8(field->get<string>(), cpp);
                        }

                        if(field->is_boolean())
                        {
                            return string(field->get<bool>() ? (cpp ? "true" : "True") : (cpp ? "false" : "False"));
                        }

                        return field->dump() + (cpp ? (wide_number ? "ull" : "u") : "");
                    };

                    result += cpp ? "easyvrui::rich_text_t{" : "easyvrui.rich_text(";
                    result += ((((quote_utf8(run.at("text").get<string>(), cpp) + ", ") + get_optional(run, "foreground_color")) + ", ") + get_optional(run, "background_color")) + ", ";
                    result += cpp ? "easyvrui::rich_text_font_t{" : "easyvrui.rich_text_font(";
                    const auto &face = run.at("font");
                    result += (((((((((get_optional(face, "family") + ", ") + get_optional(face, "size", true)) + ", ") + get_optional(face, "bold")) + ", ") + get_optional(face, "italic")) + ", ") + get_optional(face, "underline")) + ", ") + get_optional(face, "strikethrough");
                    result += cpp ? "}}" : "))";
                }

                return result + (cpp ? "}" : "]");
            }

            if((type == "rect") || (type == "vec3"))
            {
                string value = cpp ? ((type == "rect") ? "easyvrui::rectangle_t{" : "easyvrui::vec3_t{") : ((type == "rect") ? "easyvrui.rect(" : "easyvrui.vec3(");
                vector<string> field_list = (type == "rect") ? vector<string>{"left", "top", "width", "height"} : vector<string>{"x", "y", "z"};

                for(size_t index = 0u;index < field_list.size();index++)
                {
                    if(index > 0u)
                    {
                        value += ", ";
                    }

                    value += raw.at(field_list[index]).dump();

                    if(cpp && (type == "rect"))
                    {
                        value += "ull";
                    }
                }

                return value + (cpp ? "}" : ")");
            }

            if(type == "reference")
            {
                return cpp ? ("easyvrui::reference_object_t::" + raw.get<string>()) : ("easyvrui.reference_object." + raw.get<string>());
            }

            if(type == "tab_position")
            {
                return cpp ? ("easyvrui::tab_position_t::" + raw.get<string>()) : ("easyvrui.tab_position." + raw.get<string>());
            }

            if(type == "startup_position")
            {
                return cpp ? ("easyvrui::startup_position_t::" + raw.get<string>()) : ("easyvrui.startup_position." + raw.get<string>());
            }

            if(type == "grid_selection_mode")
            {
                return cpp ? ("easyvrui::grid_selection_mode_t::" + raw.get<string>()) : ("easyvrui.grid_selection_mode." + raw.get<string>());
            }

            if(type == "reference_set")
            {
                string value = cpp ? "std::set<easyvrui::reference_object_t>{" : "{";

                for(size_t index = 0u;index < raw.size();index++)
                {
                    if(index > 0u)
                    {
                        value += ", ";
                    }

                    value += cpp ? ("easyvrui::reference_object_t::" + raw.at(index).get<string>()) : ("easyvrui.reference_object." + raw.at(index).get<string>());
                }

                return (!cpp && raw.empty()) ? "set()" : (value + "}");
            }

            if(type.starts_with("vector_") || type.starts_with("list_"))
            {
                string scalar = type.substr(type.find('_') + 1u);
                string native_type = (scalar == "string") ? "std::u32string" : ((scalar == "double") ? "double" : (scalar + "_t"));
                string value = cpp ? (((type.starts_with("vector_") ? "std::vector<" : "std::list<") + native_type) + ">{") : "[";

                for(size_t index = 0u;index < raw.size();index++)
                {
                    if(index > 0u)
                    {
                        value += ", ";
                    }

                    value += render_value(nlohmann::json{{"type", scalar}, {"value", raw.at(index)}}, cpp);
                }

                if(!cpp && !raw.empty())
                {
                    value += ",";
                }

                return value + (cpp ? "}" : "]");
            }

            throw designer_error(U"designer_export_property", "property_type_is_supported");
        }

        static bool get_is_asset(const node_t &item, const u32string &name)
        {
            auto type = item.schema.at(name).type;
            return (type == designer_value_type_t::image) || (type == designer_value_type_t::icon);
        }

        template <typename value_type>
        static const value_type &get_asset_value(const design_node_t &node, const u32string &name)
        {
            const auto &value = node.property_map.get_value(name);

            if(!holds_alternative<value_type>(value))
            {
                throw designer_error(U"designer_export_property", "extra_has_declared_native_type");
            }

            return get<value_type>(value);
        }

        void prepare_node(const design_node_t &node, uint64_t parent)
        {
            node_t item;
            item.node = &node;
            item.parent = parent;
            item.variable = (parent == 0u) ? get_identifier(node.name) : get_member_name(node.name);

            if((parent != 0u) && !member_name_set.insert(item.variable).second)
            {
                throw designer_error(U"designer_duplicate_name", "export_member_name_is_unique_in_the_form");
            }

            item.type = node.type;
            item.schema = design_schema::get_property_map(item.type);
            const auto &schema = item.schema;

            for(const auto &[name, value] : node.property_map.get_item_list())
            {
                design_serialization::encode_property(value);
                auto found = schema.find(name);

                if(((((found == schema.end()) || found->second.read_only) || !found->second.persisted) || found->second.setter_name.empty()) || ((found->second.value_index != value.index()) && !(found->second.nullable && holds_alternative<monostate>(value))))
                {
                    throw designer_error(U"designer_export_property", "property_is_writable_with_exact_native_type");
                }
            }

            const auto &definition_list = registry.get_property_definition_list(item.type);
            const auto &default_value = registry.get_default_property_map(item.type);
            auto minimum_definition = ranges::find(definition_list, designer_range_role_t::minimum, &designer_property_definition_t::range_role);
            auto maximum_definition = ranges::find(definition_list, designer_range_role_t::maximum, &designer_property_definition_t::range_role);

            if((minimum_definition != definition_list.end()) && (maximum_definition != definition_list.end()))
            {
                const auto &minimum = node.property_map.contains(minimum_definition->name) ? node.property_map.get_value(minimum_definition->name) : default_value.get_value(minimum_definition->name);
                const auto &maximum = node.property_map.contains(maximum_definition->name) ? node.property_map.get_value(maximum_definition->name) : default_value.get_value(maximum_definition->name);

                bool valid = visit([&maximum](const auto &value)
                {
                    using value_type = remove_cvref_t<decltype(value)>;

                    if constexpr(is_arithmetic_v<value_type> && !is_same_v<value_type, bool>)
                    {
                        return value < get<value_type>(maximum);
                    }

                    return false;
                },
                minimum);

                if(!valid)
                {
                    throw designer_error(U"designer_export_property", "minimum < maximum");
                }
            }

            bool table = design_schema::get_control_registration(item.type).content_type == designer_content_type_t::table;

            if((!node.column_list.empty() || !node.row_list.empty()) && !table)
            {
                throw designer_error(U"designer_export_property", "column_and_row_lists_belong_to_table");
            }

            if(table)
            {
                item.column_list = node.column_list;

                for(const auto &column : item.column_list)
                {
                    if(column.width == 0u)
                    {
                        throw designer_error(U"designer_export_property", "column_width > 0");
                    }
                }

                item.row_list = design_serialization::encode_row_list(node.row_list);

                for(auto &row : item.row_list)
                {
                    if(!row.is_array() || (row.size() > item.column_list.size()))
                    {
                        throw designer_error(U"designer_export_property", "row_is_array_within_column_count");
                    }

                    for(auto &cell : row)
                    {
                        if((design_schema::get_control_registration(item.type).content_type == designer_content_type_t::table) && design_schema::get_control_registration(item.type).text_cell_only)
                        {
                            if(!cell.is_string())
                            {
                                cell = cell.dump();
                            }

                            continue;
                        }

                        bool valid = (cell.is_string() || cell.is_boolean()) || cell.is_number();

                        if((!valid || (cell.is_number_float() && !isfinite(cell.get<double>()))) || (cell.is_number_unsigned() && (cell.get<uint64_t>() > static_cast<uint64_t>(numeric_limits<int64_t>::max()))))
                        {
                            throw designer_error(U"designer_export_property", "cell_has_supported_native_type");
                        }
                    }
                }
            }

            if(design_schema::get_control_registration(node.type).content_type == designer_content_type_t::tree)
            {
                if(design_schema::get_control_registration(item.type).content_type != designer_content_type_t::tree)
                {
                    throw designer_error(U"designer_export_property", "control_is_treeview");
                }

                item.tree_list = design_serialization::encode_tree_node_list(node.node_list);
            }

            for(const auto &[name, definition] : schema)
            {
                bool icon = definition.type == designer_value_type_t::icon;
                bool image = definition.type == designer_value_type_t::image;

                if((!icon && !image) || !node.property_map.contains(name))
                {
                    continue;
                }

                const auto &encoded = get_asset_value<u32string>(node, name);

                if(!encoded.empty())
                {
                    item.image_data = form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(encoded));

                    if(icon)
                    {
                        drawing_image::load_ico(item.image_data);
                    }
                    else
                    {
                        drawing_image::load_memory(item.image_data);
                    }

                    item.image_relative = ((("resources/" + file_stem) + "_") + to_string(node.key)) + (icon ? ".ico" : ".image");
                }
            }

            if(!node.button_list.empty() && (design_schema::get_control_registration(item.type).content_type != designer_content_type_t::toolbar))
            {
                throw designer_error(U"designer_export_property", "button_list_belongs_to_toolbar");
            }

            if(design_schema::get_control_registration(item.type).content_type == designer_content_type_t::toolbar)
            {
                set<u32string> name_set;

                for(size_t index = 0u;index < node.button_list.size();index++)
                {
                    const auto &button = node.button_list[index];

                    if((button.name.empty() || (button.name.find(U'\0') != u32string::npos)) || !name_set.insert(button.name).second)
                    {
                        throw designer_error(U"designer_export_property", "toolbar_button_names_are_unique");
                    }

                    button_t entry;
                    entry.button = &button;
                    entry.variable = get_member_name(button.name);

                    if(!member_name_set.insert(entry.variable).second)
                    {
                        throw designer_error(U"designer_duplicate_name", "export_member_name_is_unique_in_the_form");
                    }

                    if(!button.icon.empty())
                    {
                        entry.image_data = form_designer_support::decode_base64(form_designer_support::convert_u32str_to_str(button.icon));
                        drawing_image::load_ico(entry.image_data);
                        entry.image_relative = ((((("resources/" + file_stem) + "_") + to_string(node.key)) + "_button_") + to_string(index)) + ".ico";
                    }

                    item.button_list.push_back(move(entry));
                }
            }

            variable_map[node.key] = item.variable;
            node_list.push_back(move(item));

            for(const auto &child : node.child_list)
            {
                prepare_node(child, node.key);
            }
        }

        static string render_cell(const nlohmann::json &cell, bool cpp)
        {
            if(cell.is_number_unsigned() && (cell.get<uint64_t>() > static_cast<uint64_t>(numeric_limits<int64_t>::max())))
            {
                throw designer_error(U"designer_export_property", "cell.get<uint64_t>() <= numeric_limits<int64_t>::max()");
            }

            if(cell.is_string())
            {
                return quote_utf8(cell.get<string>(), cpp);
            }

            if(cell.is_boolean())
            {
                return cell.get<bool>() ? (cpp ? "true" : "True") : (cpp ? "false" : "False");
            }

            if(cpp && cell.is_number_integer())
            {
                int64_t value = cell.get<int64_t>();
                return (value == numeric_limits<int64_t>::min()) ? "std::numeric_limits<int64_t>::min()" : (("int64_t{" + to_string(value)) + "ll}");
            }

            return cell.dump();
        }

        string render_cpp_tree(const nlohmann::json &tree, const string &prefix, string &result) const
        {
            string value = "{";

            for(size_t index = 0u;index < tree.size();index++)
            {
                if(index > 0u)
                {
                    value += ", ";
                }

                const auto &node = tree.at(index);
                string variable = (prefix + "_") + to_string(index);
                string branch = render_cpp_tree(node.at("node_list"), variable + "_child", result);
                string expanded = node.at("expanded").get<bool>() ? "true" : "false";
                string text = quote_utf8(node.at("text").get<string>(), true);
                string tag = quote_utf8(node.at("tag").get<string>(), true);
                result += (((((("    auto " + variable) + " = std::make_shared<easyvrui::tree_node>(") + text) + ", ") + expanded) + ", ") + (tag + ");\n");

                if(!node.at("node_list").empty())
                {
                    result += ((("    " + variable) + "->get_node_list().assign(") + branch) + ");\n";
                }

                value += variable;
            }

            return value + "}";
        }

        static void render_python_record(const string &type, const string &variable, const vector<pair<string, string>> &field_list, string &result)
        {
            result += (("        " + variable) + " = easyvrui.") + (type + "()\n");

            for(const auto &[name, value] : field_list)
            {
                result += ((("        " + variable) + ".") + name) + ((" = " + value) + "\n");
            }
        }

        string render_python_tree(const nlohmann::json &tree, const string &prefix, string &result) const
        {
            string value = "[";

            for(size_t index = 0u;index < tree.size();index++)
            {
                if(index > 0u)
                {
                    value += ", ";
                }

                const auto &node = tree.at(index);
                string variable = (prefix + "_") + to_string(index);
                string child_list = render_python_tree(node.at("node_list"), variable + "_child", result);
                render_python_record("tree_node", variable, {{"tag", quote_utf8(node.at("tag").get<string>(), false)}, {"text", quote_utf8(node.at("text").get<string>(), false)}, {"expanded", node.at("expanded").get<bool>() ? "True" : "False"}, {"node_list", child_list}}, result);
                value += variable;
            }

            return value + "]";
        }

        vector<pair<u32string, design_property_value_t>> get_ordered_property_list(const node_t &item) const
        {
            vector<pair<u32string, design_property_value_t>> result;

            for(const auto &[name, value] : item.node->property_map.get_item_list())
            {
                if(((item.parent == 0u) && (design_schema::get_control_registration(item.type).node_type == designer_node_type_t::surface)) && (item.schema.at(name).role == designer_property_role_t::visibility))
                {
                    continue;
                }

                if(item.schema.at(name).role == designer_property_role_t::physical_scale)
                {
                    const auto &default_value = registry.get_default_property_map(item.type);

                    if(get<double>(value) == default_value.get_property<double>(name))
                    {
                        continue;
                    }
                }

                result.emplace_back(name, value);
            }

            ranges::sort(result, [&item](const auto &first, const auto &second)
            {
                auto first_phase = item.schema.at(first.first).phase;
                auto second_phase = item.schema.at(second.first).phase;

                if(first_phase != second_phase)
                {
                    return first_phase < second_phase;
                }

                if((first.first == U"curvature") != (second.first == U"curvature"))
                {
                    return second.first == U"curvature";
                }

                return first.first < second.first;
            });

            return result;
        }

        static string render_assignment(const string &prefix, const string &setter, const string &argument, bool cpp)
        {
            if(cpp)
            {
                string method = (setter == "set_item_list") ? "get_item_list().assign" : setter;
                return (((prefix + method) + "(") + argument) + ");\n";
            }

            return (((prefix + setter.substr(string_view("set_").size())) + " = ") + argument) + "\n";
        }

        string render_property_setter(const node_t &item, const u32string &name, const design_property_value_t &value, bool cpp, const string &indent) const
        {
            const auto &definition = item.schema.at(name);
            string object = get_object(item.node->key, cpp);
            string setter = form_designer_support::convert_u32str_to_str(definition.setter_name);
            string argument;

            if(definition.enum_type.empty())
            {
                argument = render_value(design_serialization::encode_property(value), cpp);
            }
            else
            {
                auto member = form_designer_support::convert_u32str_to_str(get<u32string>(value));
                const auto &definition_list = design_schema::get_property_definition_list(item.type);

                auto found = ranges::find_if(definition_list, [&name](const designer_property_definition_t &candidate)
                {
                    return candidate.name == name;
                });

                const auto &choice_list = found->choice_list.at("");

                if(ranges::find(choice_list, grid_value_t{get<u32string>(value)}) == choice_list.end())
                {
                    throw designer_error(U"designer_export_property", "enum_value_is_valid");
                }

                argument = cpp ? ((("easyvrui::" + definition.enum_type) + "_t::") + member) : ((("easyvrui." + definition.enum_type) + ".") + member);
            }

            return render_assignment((indent + object) + (cpp ? "->" : "."), setter, argument, cpp);
        }

        string render_property_list(const node_t &item, bool cpp) const
        {
            string result;
            string indent = cpp ? "    " : "        ";
            string object = get_object(item.node->key, cpp);
            auto ordered = get_ordered_property_list(item);
            optional<u32string> minimum;
            optional<u32string> maximum;
            optional<u32string> range_value;

            for(const auto &[name, value] : ordered)
            {
                const auto &definition = item.schema.at(name);

                if(get_is_asset(item, name))
                {
                    continue;
                }

                if(definition.range_role == designer_range_role_t::minimum)
                {
                    minimum = name;
                }
                else if(definition.range_role == designer_range_role_t::maximum)
                {
                    maximum = name;
                }
                else if(definition.range_role == designer_range_role_t::value)
                {
                    range_value = name;
                }
                else
                {
                    result += render_property_setter(item, name, value, cpp, indent);
                }
            }

            if(minimum || maximum)
            {
                string threshold = minimum ? render_value(design_serialization::encode_property(item.node->property_map.get_value(*minimum)), cpp) : (object + (cpp ? "->get_minimum()" : ".minimum"));
                string current_maximum = object + (cpp ? "->get_maximum()" : ".maximum");
                string inner_indent = indent + "    ";

                auto append_bound = [&](const optional<u32string> &name)
                {
                    if(name)
                    {
                        result += render_property_setter(item, *name, item.node->property_map.get_value(*name), cpp, inner_indent);
                    }
                };

                if(cpp)
                {
                    result += (((indent + "if(") + threshold) + ((" >= " + current_maximum) + ")\n")) + (indent + "{\n");
                    append_bound(maximum);
                    append_bound(minimum);
                    result += indent + "}\n";
                    result += indent + "else\n";
                    result += indent + "{\n";
                    append_bound(minimum);
                    append_bound(maximum);
                    result += indent + "}\n";
                }
                else
                {
                    result += ((indent + "if (") + threshold) + ((" >= " + current_maximum) + "):\n");
                    append_bound(maximum);
                    append_bound(minimum);
                    result += indent + "else:\n";
                    append_bound(minimum);
                    append_bound(maximum);
                }
            }

            if(range_value)
            {
                result += render_property_setter(item, *range_value, item.node->property_map.get_value(*range_value), cpp, indent);
            }

            return result;
        }

        static string render_resource(const string &relative, bool cpp)
        {
            if(cpp)
            {
                return ("drawing_image::load_file(easyvrui::get_application_directory() / " + quote_path(relative)) + ")";
            }

            return ("easyvrui.drawing_image.load_file(str(Path(__file__).resolve().parent / " + quote_utf8(relative, false)) + "))";
        }

        string render_metadata(const node_t &item, bool cpp) const
        {
            string object = get_object(item.node->key, cpp);
            string prefix = cpp ? (object + "->") : (object + ".");
            string result;
            string indent = cpp ? "    " : "        ";
            string suffix = cpp ? ";\n" : "\n";

            if(design_schema::get_control_registration(item.type).content_type == designer_content_type_t::table)
            {
                string value = cpp ? "{" : "[";

                for(size_t index = 0u;index < item.column_list.size();index++)
                {
                    if(index > 0u)
                    {
                        value += ", ";
                    }

                    const auto &column = item.column_list[index];
                    const auto &text = column.text;
                    auto width = column.width;

                    if(cpp)
                    {
                        string argument = ((quote(text, true) + ", ") + to_string(width)) + "ull";

                        if(design_schema::get_control_registration(item.type).text_cell_only)
                        {
                            value += ("std::make_shared<easyvrui::listview_column>(" + argument) + ")";
                        }
                        else
                        {
                            value += (("{" + argument) + (column.editable ? ", true" : ", false")) + "}";
                        }
                    }
                    else
                    {
                        string variable = (item.variable + "_column_") + to_string(index);
                        bool editable_column = !design_schema::get_control_registration(item.type).text_cell_only;
                        vector<pair<string, string>> field_list{{"text", quote(text, false)}, {"width", to_string(width)}};

                        if(editable_column)
                        {
                            field_list.emplace_back("editable", column.editable ? "True" : "False");
                        }

                        render_python_record(editable_column ? "grid_column" : "listview_column", variable, field_list, result);
                        value += variable;
                    }
                }

                if(!cpp && !item.column_list.empty())
                {
                    value += ",";
                }

                value += cpp ? "}" : "]";

                if(cpp && design_schema::get_control_registration(item.type).text_cell_only)
                {
                    result += (((indent + prefix) + "get_column_list().assign(") + value) + ");\n";
                }
                else
                {
                    result += render_assignment(indent + prefix, "set_column_list", value, cpp);
                }
            }

            if(design_schema::get_control_registration(item.type).content_type == designer_content_type_t::table)
            {
                if((design_schema::get_control_registration(item.type).content_type == designer_content_type_t::table) && design_schema::get_control_registration(item.type).text_cell_only)
                {
                    string value = cpp ? "{" : "[";

                    for(size_t row = 0u;row < item.row_list.size();row++)
                    {
                        if(row > 0u)
                        {
                            value += ", ";
                        }

                        string cell_list = cpp ? "{" : "[";

                        for(size_t column = 0u;column < item.row_list.at(row).size();column++)
                        {
                            if(column > 0u)
                            {
                                cell_list += ", ";
                            }

                            cell_list += render_cell(item.row_list.at(row).at(column), cpp);
                        }

                        cell_list += cpp ? "}" : "]";

                        if(cpp)
                        {
                            value += ("std::make_shared<easyvrui::listview_item>(std::vector<std::u32string>" + cell_list) + ")";
                        }
                        else
                        {
                            string variable = (item.variable + "_row_") + to_string(row);
                            render_python_record("listview_item", variable, {{"cell_list", cell_list}}, result);
                            value += variable;
                        }
                    }

                    if(!cpp && !item.row_list.empty())
                    {
                        value += ",";
                    }

                    value += cpp ? "}" : "]";
                    result += render_assignment(indent + prefix, "set_item_list", value, cpp);
                }
                else
                {
                    result += render_assignment(indent + prefix, "set_row_count", to_string(item.row_list.size()) + (cpp ? "ull" : ""), cpp);

                    for(size_t row = 0u;row < item.row_list.size();row++)
                    {
                        for(size_t column = 0u;column < item.row_list.at(row).size();column++)
                        {
                            if(cpp)
                            {
                                result += ((((((((indent + prefix) + "set_cell_value(") + to_string(row)) + "ull, ") + to_string(column)) + "ull, ") + render_cell(item.row_list.at(row).at(column), true)) + ")") + suffix;
                            }
                            else
                            {
                                result += ((((((((indent + "self.") + item.variable) + "[") + to_string(row)) + ", ") + to_string(column)) + "] = ") + render_cell(item.row_list.at(row).at(column), false)) + suffix;
                            }
                        }
                    }
                }
            }

            if(design_schema::get_control_registration(item.type).content_type == designer_content_type_t::tree)
            {
                string node_prefix = item.variable + "_node";
                string tree = cpp ? render_cpp_tree(item.tree_list, node_prefix, result) : render_python_tree(item.tree_list, node_prefix, result);
                result += (indent + (cpp ? (((prefix + "get_node_list().assign(") + tree) + ")") : ((prefix + "node_list = ") + tree))) + suffix;
            }

            for(const auto &[name, definition] : item.schema)
            {
                bool image = definition.type == designer_value_type_t::image;
                bool icon = definition.type == designer_value_type_t::icon;

                if(!image && !icon)
                {
                    continue;
                }

                string setter = form_designer_support::convert_u32str_to_str(definition.setter_name);

                if(item.node->property_map.contains(name) && get_asset_value<u32string>(*item.node, name).empty())
                {
                    result += render_assignment(indent + prefix, setter, cpp ? "{}" : "None", cpp);
                }

                if(!item.image_relative.empty())
                {
                    auto resource = render_resource(item.image_relative, cpp);
                    result += render_assignment(indent + prefix, setter, resource, cpp);
                }
            }

            for(const auto &entry : item.button_list)
            {
                const auto &button = *entry.button;
                string variable = (cpp ? "this->" : "self.") + entry.variable;
                string button_prefix = (indent + variable) + (cpp ? "->" : ".");
                result += render_assignment(button_prefix, "set_separator", cpp ? (button.separator ? "true" : "false") : (button.separator ? "True" : "False"), cpp);
                result += render_assignment(button_prefix, "set_enabled", cpp ? (button.enabled ? "true" : "false") : (button.enabled ? "True" : "False"), cpp);
                result += render_assignment(button_prefix, "set_tooltip_text", quote(button.tooltip_text, cpp), cpp);

                if(!entry.image_relative.empty())
                {
                    auto resource = render_resource(entry.image_relative, cpp);
                    result += render_assignment(button_prefix, "set_icon", resource, cpp);
                }

                const char *append_method = cpp ? "get_button_list().add(" : "button_list.add(";
                result += ((((indent + prefix) + append_method) + variable) + ")") + suffix;
            }

            return result;
        }

        string render_attachment(const node_t &item, bool cpp) const
        {
            if(item.parent == 0u)
            {
                return {};
            }

            string parent = get_object(item.parent, cpp);
            string child = get_object(item.node->key, cpp);
            const auto &collection = item.node->collection_name;
            string value;

            if(collection == U"page_list")
            {
                value = cpp ? (((parent + "->get_page_list().add(") + child) + ")") : (((parent + ".page_list.add(") + child) + ")");
            }
            else if(collection == U"control_list")
            {
                value = cpp ? (((parent + "->get_control_list().add(") + child) + ")") : (((parent + ".control_list.add(") + child) + ")");
            }
            else
            {
                throw designer_error(U"designer_export_property", "collection_is_supported");
            }

            return ((cpp ? "    " : "        ") + value) + (cpp ? ";\n" : "\n");
        }

        filesystem::path get_output_path(const string &name) const
        {
            return option.directory / filesystem::path(form_designer_support::convert_str_to_u32str(name));
        }

        string get_entry_stem() const
        {
            string entry = MAIN_ENTRY_NAME;

            while(design_file::is_same_path(get_output_path(entry + ".cpp"), get_output_path(file_stem + ".cpp")) || design_file::is_same_path(get_output_path(entry + ".cpp"), get_output_path(base_file_stem + ".cpp")))
            {
                entry = "entry_" + entry;
            }

            return entry;
        }

        static string get_cmake_argument(const string &value)
        {
            string escaped;

            for(char character : value)
            {
                if(character == ';')
                {
                    escaped += '\\';
                }

                escaped += character;
            }

            string delimiter = "=";

            while(escaped.find(("]" + delimiter) + "]") != string::npos)
            {
                delimiter += '=';
            }

            return (((("[" + delimiter) + "[") + escaped) + "]") + (delimiter + "]");
        }

        void write_file(const string &name, const string &text, bool replace)
        {
            filesystem::path path = get_output_path(name);

            if(design_file::write_text(path, text, replace))
            {
                output.written_file_list.push_back(path);
            }
            else
            {
                output.preserved_file_list.push_back(path);
            }
        }

        void write_file(const string &name, const vector<uint8_t> &data, bool replace)
        {
            filesystem::path path = get_output_path(name);

            if(design_file::write_data(path, data, replace))
            {
                output.written_file_list.push_back(path);
            }
            else
            {
                output.preserved_file_list.push_back(path);
            }
        }

        void write_resource()
        {
            for(const auto &item : node_list)
            {
                if(!item.image_relative.empty())
                {
                    filesystem::create_directories(get_output_path(item.image_relative).parent_path());
                    write_file(item.image_relative, item.image_data, true);
                }

                for(const auto &button : item.button_list)
                {
                    if(!button.image_relative.empty())
                    {
                        filesystem::create_directories(get_output_path(button.image_relative).parent_path());
                        write_file(button.image_relative, button.image_data, true);
                    }
                }
            }
        }

        string get_application_id() const
        {
            if(!option.application_id.empty())
            {
                return form_designer_support::convert_u32str_to_str(option.application_id);
            }

            auto manifest_path = get_output_path("app.easyvrui");

            if(filesystem::is_regular_file(manifest_path))
            {
                auto manifest = nlohmann::json::parse(design_file::read_text(manifest_path), nullptr, false);

                if((manifest.is_object() && manifest.contains("id")) && manifest.at("id").is_string())
                {
                    return manifest.at("id").get<string>();
                }
            }

            static constexpr uint64_t FNV_OFFSET = 14695981039346656037ull;
            static constexpr uint64_t FNV_PRIME = 1099511628211ull;
            uint64_t hash = FNV_OFFSET;

            for(char32_t character : filesystem::weakly_canonical(filesystem::absolute(option.directory)).generic_u32string())
            {
                hash = (hash ^ static_cast<uint64_t>(character)) * FNV_PRIME;
            }

            return "form_" + to_string(hash);
        }

        void claim_export(bool cpp)
        {
            if(document.get_path().empty())
            {
                return;
            }

            auto owner_directory = option.directory / ".easyvrui_export";
            filesystem::create_directories(owner_directory);
            auto source_path = filesystem::weakly_canonical(document.get_path());
            auto source = form_designer_support::convert_u32str_to_str(source_path.generic_u32string());
            vector<filesystem::path> claim_list{owner_directory / filesystem::path(form_designer_support::convert_str_to_u32str((cpp ? "cpp-file-" : "py-file-") + base_file_stem))};

            if(cpp)
            {
                claim_list.push_back(owner_directory / ("cpp-class-" + base_name));
            }

            for(const auto &path : claim_list)
            {
                if(!design_file::write_text(path, source, false))
                {
                    auto previous = design_file::read_text(path);

                    if(!design_file::is_same_path(source_path, filesystem::path(form_designer_support::convert_str_to_u32str(previous))))
                    {
                        throw designer_error(U"designer_export_path", (("export source " + source) + (" conflicts with " + previous)));
                    }
                }
            }
        }

    public:
        implementation(const design_document &document, const design_export_option_t &option) : document(document), option(option)
        {
            if(option.directory.empty())
            {
                throw designer_error(U"designer_export_path", "!directory.empty()");
            }

            class_name = get_identifier(option.class_name);
            file_stem = option.file_stem.empty() ? class_name : form_designer_support::convert_u32str_to_str(option.file_stem);
            filesystem::path filename(form_designer_support::convert_str_to_u32str(file_stem));

            if(((filename.has_parent_path() || filename.has_root_name()) || ((file_stem == ".") || (file_stem == ".."))) || (option.file_stem.find_first_of(U"\"<>|:*?\\/\r\n\t") != u32string::npos))
            {
                throw designer_error(U"designer_export_path", "file_stem_is_a_filename");
            }

            base_name = class_name;
            base_file_stem = file_stem;

            if(!base_name.ends_with(UI_SUFFIX))
            {
                base_name.append(UI_SUFFIX);
            }
            else if(option.create_user_file)
            {
                class_name = get_identifier(form_designer_support::convert_str_to_u32str(class_name.substr(0u, class_name.size() - UI_SUFFIX.size())));
            }

            if(!base_file_stem.ends_with(UI_SUFFIX))
            {
                base_file_stem.append(UI_SUFFIX);
            }
            else if(option.create_user_file)
            {
                file_stem.resize(file_stem.size() - UI_SUFFIX.size());

                if(file_stem.empty())
                {
                    file_stem = class_name;
                }
            }

            if(document.get_root().type != U"window")
            {
                throw designer_error(U"designer_export_property", "root.type == window");
            }

            prepare_node(document.get_root(), 0u);

            for(const auto &item : node_list)
            {
                for(const auto &[name, value] : item.node->property_map.get_item_list())
                {
                    if(!get_is_asset(item, name))
                    {
                        render_value(design_serialization::encode_property(value), true);
                    }
                }
            }
        }

        design_export_result_t export_python()
        {
            if(option.create_user_file)
            {
                auto module_path = get_output_path(file_stem + ".py");

                for(const char *reserved : {"easyvrui.py", "pathlib.py", "runpy.py"})
                {
                    if(design_file::is_same_path(module_path, get_output_path(reserved)))
                    {
                        throw designer_error(U"designer_export_path", ("Python business module name is reserved: " + file_stem));
                    }
                }
            }

            if((option.create_project && option.create_user_file) && design_file::is_same_path(get_output_path(file_stem + ".py"), get_output_path("main.py")))
            {
                throw designer_error(U"designer_export_path", "main.py is reserved for the Python project entry");
            }

            string root_type = form_designer_support::convert_u32str_to_str(document.get_root().type);
            string code;

            if(ranges::any_of(node_list, [](const auto &item)
            {
                return item.node->type == U"datetime_selector";

            }))
            {
                code += "from datetime import datetime as _datetime\n";
            }

            code += (("from pathlib import Path\nimport easyvrui\n\nclass " + base_name) + "(easyvrui.") + root_type;
            code += ("):\n    def __init__(self, name = " + quote(document.get_root().name, false)) + "):\n        super().__init__(name)\n";

            for(const auto &item : node_list)
            {
                if(item.parent != 0u)
                {
                    code += ((((("        self." + item.variable) + " = easyvrui.") + form_designer_support::convert_u32str_to_str(item.type)) + "(") + quote(item.node->name, false)) + ")\n";
                }

                for(const auto &entry : item.button_list)
                {
                    code += (("        self." + entry.variable) + " = easyvrui.toolbar_button(") + (quote(entry.button->name, false) + ")\n");
                }
            }

            for(const auto &item : node_list)
            {
                code += render_attachment(item, false);
            }

            for(const auto &item : node_list)
            {
                code += render_metadata(item, false);
                code += render_property_list(item, false);
            }

            while(!code.empty() && (code.back() == '\n'))
            {
                code.pop_back();
            }

            auto module_name = form_designer_support::convert_str_to_u32str(base_file_stem);
            string user = ((("from pathlib import Path\nimport runpy\n\n" + base_name) + (" = runpy.run_path(str(Path(__file__).with_name(" + quote(module_name + U".py", false))) + (")))[\"" + base_name)) + "\"]";
            user += ((((("\n\nclass " + class_name) + "(") + base_name) + "):\n    def __init__(self, name = ") + quote(document.get_root().name, false)) + "):\n        super().__init__(name)";
            filesystem::create_directories(option.directory);
            claim_export(false);
            write_resource();
            write_file(base_file_stem + ".py", code, true);

            if(option.create_user_file)
            {
                write_file(file_stem + ".py", user, false);
            }

            if(option.create_project)
            {
                string main = "from pathlib import Path\nimport runpy\nimport easyvrui";
                main += "\n\ndef main():\n    easyvrui.set_application_name(" + quote(document.get_root().name, false);
                main += ")\n    component = runpy.run_path(str(Path(__file__).with_name(" + quote(form_designer_support::convert_str_to_u32str((option.create_user_file ? file_stem : base_file_stem) + ".py"), false);
                main += ")))[" + quote(form_designer_support::convert_str_to_u32str(option.create_user_file ? class_name : base_name), false);
                main += "]\n    item = component";
                main += "()\n    item.show()\n    easyvrui.run(" + quote(document.get_root().name, false);
                main += ")\n\nif __name__ == \"__main__\":\n    main()";
                string entry_stem = MAIN_ENTRY_NAME;
                write_file(entry_stem + ".py", main, true);
                write_file("requirements.txt", "", false);
                nlohmann::json manifest{{"id", get_application_id()}, {"name", nlohmann::json{{"en", form_designer_support::convert_u32str_to_str(document.get_root().name)}}}, {"launch", nlohmann::json{{"runtime", "python"}, {"script", "main.py"}}}};
                write_file("app.easyvrui", design_serialization::format_json(manifest), true);
            }

            return output;
        }

        design_export_result_t export_cpp()
        {
            if(option.create_user_file && (class_name == "easyvrui"))
            {
                throw designer_error(U"designer_export_path", ("C++ business class name is reserved: " + class_name));
            }

            if(option.create_project && option.create_user_file)
            {
                auto header_path = get_output_path(file_stem + ".h");
                auto source_path = get_output_path(file_stem + ".cpp");
                bool has_header = filesystem::is_regular_file(header_path);
                bool has_source = filesystem::is_regular_file(source_path);

                if(has_header != has_source)
                {
                    auto missing = (has_header ? source_path : header_path).generic_u32string();
                    throw designer_error(U"designer_export_path", ("business file is missing: " + form_designer_support::convert_u32str_to_str(missing)));
                }
            }

            string member;
            string constructor;
            string root_type = "easyvrui::" + form_designer_support::convert_u32str_to_str(document.get_root().type);

            for(const auto &item : node_list)
            {
                if(item.parent != 0u)
                {
                    string type = form_designer_support::convert_u32str_to_str(item.type);
                    member += ((("        std::shared_ptr<easyvrui::" + type) + "> ") + item.variable) + ";\n";
                    constructor += ((((("    this->" + item.variable) + " = std::make_shared<easyvrui::") + type) + ">(") + quote(item.node->name, true)) + ");\n";
                }

                for(const auto &entry : item.button_list)
                {
                    member += ("        std::shared_ptr<easyvrui::toolbar_button> " + entry.variable) + ";\n";
                    constructor += (("    this->" + entry.variable) + " = std::make_shared<easyvrui::toolbar_button>(") + (quote(entry.button->name, true) + ");\n");
                }
            }

            for(const auto &item : node_list)
            {
                constructor += render_attachment(item, true);
            }

            for(const auto &item : node_list)
            {
                constructor += render_metadata(item, true);
                constructor += render_property_list(item, true);
            }

            string header = "#pragma once\n\n#include <easyvrui.h>\n";
            header += ((("#include <memory>\n#include <string>\n\nclass " + base_name) + " : public ") + root_type) + "\n{\n    public:\n";
            header += member;
            string implementation = ("#include \"" + base_file_stem) + ".h\"\n#include <easyvrui.h>\n#include <cstddef>\n#include <cstdint>\n#include <filesystem>\n#include <limits>\n#include <list>\n#include <memory>\n#include <optional>\n#include <set>\n#include <string>\n#include <vector>\n\n";
            implementation += ((((base_name + "::") + base_name) + "(const std::u32string &name) : ") + root_type) + ("(name)\n{\n" + constructor);
            implementation += "}";
            string user_header = ((((("#pragma once\n\n#include \"" + base_file_stem) + ".h\"\n\nclass ") + class_name) + " : public ") + base_name) + "\n{\n    public:\n";
            string user_source = ((((((("#include \"" + file_stem) + ".h\"\n\n") + class_name) + "::") + class_name) + "(const std::u32string &name) : ") + base_name) + "(name)\n{\n}";

            if(!member.empty())
            {
                header += "\n";
            }

            header += (("        explicit " + base_name) + "(const std::u32string &name = ") + (quote(document.get_root().name, true, false) + ");\n};");
            user_header += (("        explicit " + class_name) + "(const std::u32string &name = ") + (quote(document.get_root().name, true, false) + ");\n};");
            filesystem::create_directories(option.directory);
            claim_export(true);
            write_resource();
            write_file(base_file_stem + ".h", header, true);
            write_file(base_file_stem + ".cpp", implementation, true);

            if(option.create_user_file)
            {
                bool header_exists = filesystem::exists(get_output_path(file_stem + ".h"));
                bool source_exists = filesystem::exists(get_output_path(file_stem + ".cpp"));

                if(header_exists || source_exists)
                {
                    if(header_exists)
                    {
                        output.preserved_file_list.push_back(get_output_path(file_stem + ".h"));
                    }

                    if(source_exists)
                    {
                        output.preserved_file_list.push_back(get_output_path(file_stem + ".cpp"));
                    }
                }
                else
                {
                    write_file(file_stem + ".h", user_header, false);
                    write_file(file_stem + ".cpp", user_source, false);
                }
            }

            if(option.create_project)
            {
                string main = "#include \"" + (option.create_user_file ? file_stem : base_file_stem);
                main += ".h\"\n#include <easyvrui.h>\n#include <memory>\n\nint main()\n{\n    easyvrui::set_application_name(" + quote(document.get_root().name, true);
                main += ");\n    auto item = std::make_shared<" + (option.create_user_file ? class_name : base_name);
                main += ">();\n    item->show();\n    easyvrui::run(" + quote(document.get_root().name, true);
                main += ");\n    return 0;\n}";
                auto entry_stem = get_entry_stem();
                write_file(entry_stem + ".cpp", main, false);
                string sdk = option.sdk_directory.generic_string();
                string bracket = "=";

                while(sdk.find(("]" + bracket) + "]") != string::npos)
                {
                    bracket += '=';
                }

                ostringstream cmake;
                string target = "easyvrui_form_" + class_name;
                cmake << "cmake_minimum_required(VERSION 3.24)\n";
                ((cmake << "project(") << class_name) << " LANGUAGES CXX)\n";
                ((((((cmake << "set(EASYVRUI_SDK_SOURCE [") << bracket) << "[") << sdk) << "]") << bracket) << "] CACHE PATH \"\")\n";
                cmake << "include(\"${EASYVRUI_SDK_SOURCE}/engine_interface/cmake/EngineInterfaceApplication.cmake\")\n";
                (((((cmake << "add_executable(") << target) << " ") << get_cmake_argument(entry_stem + ".cpp")) << " ") << get_cmake_argument(base_file_stem + ".cpp");

                if(option.create_user_file)
                {
                    (cmake << " ") << get_cmake_argument(file_stem + ".cpp");
                }

                cmake << ")\n";
                ((((cmake << "set_target_properties(") << target) << " PROPERTIES OUTPUT_NAME ") << class_name) << ")\n";
                ((cmake << "easyvrui_link_selected_api(") << target) << ")\n";
                ((cmake << "easyvrui_deploy_runtime(") << target) << " \"${EASYVRUI_API_LINK_SHARED}\")\n";
                ((cmake << "target_compile_options(") << target) << " PRIVATE /utf-8 /EHsc)\n";
                ((((cmake << "add_custom_command(TARGET ") << target) << " POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different \"${CMAKE_CURRENT_SOURCE_DIR}/app.easyvrui\" \"$<TARGET_FILE_DIR:") << target) << ">/app.easyvrui\")\n";
                filesystem::create_directories(option.directory / "resources");
                ((((cmake << "add_custom_command(TARGET ") << target) << " POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory \"${CMAKE_CURRENT_SOURCE_DIR}/resources\" \"$<TARGET_FILE_DIR:") << target) << ">/resources\")";
                write_file("CMakeLists.txt", cmake.str(), false);
                nlohmann::json manifest{{"id", get_application_id()}, {"name", nlohmann::json{{"en", form_designer_support::convert_u32str_to_str(document.get_root().name)}}}, {"launch", nlohmann::json{{"runtime", "native"}, {"executable", class_name + ".exe"}}}};
                write_file("app.easyvrui", design_serialization::format_json(manifest), true);
            }

            return output;
        }
};

design_export_result_t design_exporter::export_python(const design_document &document, const design_export_option_t &option)
{
    try
    {
        implementation writer(document, option);
        return writer.export_python();
    }
    catch(const designer_error &)
    {
        throw;
    }
    catch(const exception &)
    {
        throw designer_error(U"designer_export_property", "export_python(document, option)");
    }
}

design_export_result_t design_exporter::export_cpp(const design_document &document, const design_export_option_t &option)
{
    try
    {
        implementation writer(document, option);
        return writer.export_cpp();
    }
    catch(const designer_error &)
    {
        throw;
    }
    catch(const exception &)
    {
        throw designer_error(U"designer_export_property", "export_cpp(document, option)");
    }
}