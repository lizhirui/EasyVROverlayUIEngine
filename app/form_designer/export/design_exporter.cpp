#include "design_exporter.h"
#include "design_schema.h"
#include "drawing_image.h"
#include "../driver/design_file.h"
#include "../document/design_serialization.h"
#include "../designer_error.h"
#include "easyvr/common/text_encoding.h"
#include <json.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace std;
using namespace easyvr;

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
            vector<grid_column_t> column_list;
            json row_list = json::array();
            json tree_list = json::array();
            vector<button_t> button_list;
            vector<uint8_t> image_data;
            string image_relative;
        };

        const design_document &document;
        const design_export_option_t &option;
        vector<node_t> node_list;
        map<uint64_t, string> variable_map;
        map<u32string, string> handler_map;
        string class_name;
        string file_stem;
        string base_name;
        string base_file_stem;
        static constexpr char MAIN_ENTRY_NAME[] = "main";
        design_export_result_t output;

        static string get_identifier(const u32string &name)
        {
            static const set<string> RESERVED{"alignas", "alignof", "and", "and_eq", "as", "asm", "assert", "async", "auto", "await", "bitand", "bitor", "bool", "break", "case", "catch", "char", "char16_t", "char32_t", "char8_t", "class", "co_await", "co_return", "co_yield", "compl", "concept", "const", "const_cast", "consteval", "constexpr", "constinit", "continue", "decltype", "def", "default", "del", "delete", "do", "double", "dynamic_cast", "elif", "else", "enum", "except", "explicit", "export", "extern", "false", "finally", "float", "for", "friend", "from", "global", "goto", "if", "import", "in", "inline", "int", "is", "lambda", "long", "match", "mutable", "namespace", "new", "noexcept", "none", "nonlocal", "not", "not_eq", "nullptr", "operator", "or", "or_eq", "pass", "private", "protected", "public", "raise", "register", "reinterpret_cast", "requires", "return", "self", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "super", "switch", "template", "this", "thread_local", "throw", "true", "try", "type", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while", "with", "xor", "xor_eq", "yield"};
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
            else if((isdigit(static_cast<uint8_t>(value.front())) || RESERVED.contains(value)) || (value == MAIN_ENTRY_NAME))
            {
                value = "form_" + value;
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
            return quote(convert_str_to_u32str(text), cpp);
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

            return cpp ? found->second : ("self." + found->second);
        }

        string render_value(const json &encoded, bool cpp) const
        {
            string type = encoded.at("type").get<string>();
            const auto &raw = encoded.at("value");

            if(type == "null")
            {
                return cpp ? "std::nullopt" : "None";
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
                return cpp ? (((((((("easyvr::font_t{" + family) + ", ") + raw.at("size").dump()) + "ull, ") + bold) + ", ") + italic) + "}") : (((((((("native.font(" + family) + ", ") + raw.at("size").dump()) + ", ") + bold) + ", ") + italic) + ")");
            }

            if((type == "rect") || (type == "vec3"))
            {
                string value = cpp ? ((type == "rect") ? "easyvr::rectangle_t{" : "easyvr::vec3_t{") : ((type == "rect") ? "native.rect(" : "native.vec3(");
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
                string reference = raw.at("type").get<string>();

                if(reference == "window")
                {
                    string object = get_object(raw.at("window").get<uint64_t>(), cpp);
                    return cpp ? (("easyvr::reference_object_t{easyvr::reference_object_type_t::window, " + object) + "->get_id()}") : object;
                }

                if(raw.at("window") != 0u)
                {
                    throw designer_error(U"designer_export_reference", "reference.window == 0");
                }

                return cpp ? (("easyvr::reference_object_t{easyvr::reference_object_type_t::" + reference) + ", 0u}") : quote_utf8(reference, false);
            }

            if(type == "tab_position")
            {
                return cpp ? ("easyvr::tab_position_t::" + raw.get<string>()) : ("native.tab_position." + raw.get<string>());
            }

            if(type == "startup_position")
            {
                return cpp ? ("easyvr::startup_position_t::" + raw.get<string>()) : ("native.startup_position." + raw.get<string>());
            }

            if(type == "grid_selection_mode")
            {
                return cpp ? ("easyvr::grid_selection_mode_t::" + raw.get<string>()) : ("native.grid_selection_mode." + raw.get<string>());
            }

            if(type == "reference_set")
            {
                string value = cpp ? "std::set<easyvr::reference_object_type_t>{" : "{";

                for(size_t index = 0u;index < raw.size();index++)
                {
                    if(index > 0u)
                    {
                        value += ", ";
                    }

                    value += cpp ? ("easyvr::reference_object_type_t::" + raw.at(index).get<string>()) : quote_utf8(raw.at(index).get<string>(), false);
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

                    value += render_value(json{{"type", scalar}, {"value", raw.at(index)}}, cpp);
                }

                return value + (cpp ? "}" : "]");
            }

            throw designer_error(U"designer_export_property", "property_type_is_supported");
        }

        static bool is_internal_offset(const u32string &name)
        {
            return ((name == U"scroll_offset") || (name == U"horizontal_scroll_offset")) || (name == U"vertical_scroll_offset");
        }

        static bool is_extra(const u32string &name)
        {
            static const set<u32string> EXTRA_SET{U"image", U"icon"};
            return EXTRA_SET.contains(name);
        }

        template <typename value_type>
        static const value_type &get_extra(const design_node_t &node, const u32string &name)
        {
            const auto &value = node.property_map.get_value(name);

            if(!holds_alternative<value_type>(value))
            {
                throw designer_error(U"designer_export_property", "extra_has_declared_native_type");
            }

            return get<value_type>(value);
        }

        static void validate_tree_data(const json &value, set<string> &name_set, size_t depth)
        {
            if(!value.is_array())
            {
                throw designer_error(U"designer_export_property", "node_list.is_array()");
            }

            for(const auto &node : value)
            {
                if((((!node.is_object() || !node.contains("name")) || !node.contains("text")) || !node.at("name").is_string()) || !node.at("text").is_string())
                {
                    throw designer_error(U"designer_export_property", "tree_node_has_name_and_text");
                }

                string name = node.at("name").get<string>();

                if((name.empty() || (name.find('\0') != string::npos)) || !name_set.insert(name).second)
                {
                    throw designer_error(U"designer_export_property", "tree_node_names_are_unique");
                }

                for(auto field = node.begin();field != node.end();field++)
                {
                    if(((field.key() != "name") && (field.key() != "text")) && (field.key() != "child_list"))
                    {
                        throw designer_error(U"designer_export_property", "tree_node_field_is_supported");
                    }
                }

                if(node.contains("child_list"))
                {
                    validate_tree_data(node.at("child_list"), name_set, depth + size_t{1u});
                }
            }
        }

        void prepare_node(const design_node_t &node, uint64_t parent)
        {
            node_t item;
            item.node = &node;
            item.parent = parent;
            item.variable = (("node_" + get_identifier(node.name)) + "_") + to_string(node.key);
            item.type = node.type;
            auto schema = design_schema::get_property_map(item.type);
            auto event_set = design_schema::get_event_set(item.type);

            for(const auto &[name, value] : node.property_map.get_item_list())
            {
                design_serialization::encode_property(value);

                if(is_extra(name))
                {
                    continue;
                }

                auto found = schema.find(name);

                if(((found == schema.end()) || found->second.read_only) || ((found->second.value_index != value.index()) && !(found->second.nullable && holds_alternative<monostate>(value))))
                {
                    throw designer_error(U"designer_export_property", "property_is_writable_with_exact_native_type");
                }
            }

            for(const auto &[event, handler] : node.event_handler_map)
            {
                if(!event_set.contains(event))
                {
                    throw designer_error(U"designer_export_event", "event_set.contains(event)");
                }

                if(!handler_map.contains(handler))
                {
                    static constexpr uint64_t HASH_OFFSET = 14695981039346656037ull;
                    static constexpr uint64_t HASH_PRIME = 1099511628211ull;
                    uint64_t hash = HASH_OFFSET;

                    for(char32_t character : handler)
                    {
                        hash = (hash ^ static_cast<uint64_t>(character)) * HASH_PRIME;
                    }

                    handler_map.emplace(handler, (("handler_" + get_identifier(handler)) + "_") + to_string(hash));
                }
            }

            bool table = (item.type == U"listview") || (item.type == U"grid");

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
                        if(item.type == U"listview")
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

            if(node.type == U"treeview")
            {
                if(item.type != U"treeview")
                {
                    throw designer_error(U"designer_export_property", "control_is_treeview");
                }

                item.tree_list = design_serialization::encode_tree_node_list(node.node_list);
                set<string> name_set;
                validate_tree_data(item.tree_list, name_set, 0u);
            }

            if((node.property_map.contains(U"icon") && ((item.type != U"window") && (item.type != U"menuitem"))) || (node.property_map.contains(U"image") && (item.type != U"image")))
            {
                throw designer_error(U"designer_export_property", "control_supports_resource_property");
            }

            if(node.property_map.contains(U"icon"))
            {
                const auto &encoded = get_extra<u32string>(node, U"icon");

                if(!encoded.empty())
                {
                    item.image_data = decode_base64(convert_u32str_to_str(encoded));
                    drawing_image::load_ico(item.image_data);
                    item.image_relative = ((("resources/" + class_name) + "_") + to_string(node.key)) + ".ico";
                }
            }

            if(node.property_map.contains(U"image"))
            {
                const auto &encoded = get_extra<u32string>(node, U"image");

                if(!encoded.empty())
                {
                    item.image_data = decode_base64(convert_u32str_to_str(encoded));
                    drawing_image::load_memory(item.image_data);
                    item.image_relative = ((("resources/" + class_name) + "_") + to_string(node.key)) + ".image";
                }
            }

            if(!node.button_list.empty() && (item.type != U"toolbar"))
            {
                throw designer_error(U"designer_export_property", "button_list_belongs_to_toolbar");
            }

            if(item.type == U"toolbar")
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
                    entry.variable = (item.variable + "_button_") + to_string(index);

                    if(!button.icon.empty())
                    {
                        entry.image_data = decode_base64(convert_u32str_to_str(button.icon));
                        drawing_image::load_ico(entry.image_data);
                        entry.image_relative = ((((("resources/" + class_name) + "_") + to_string(node.key)) + "_button_") + to_string(index)) + ".ico";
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

        static string render_cell(const json &cell, bool cpp)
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

        string render_tree(const json &tree, bool cpp) const
        {
            string value = cpp ? "{" : "[";

            for(size_t index = 0u;index < tree.size();index++)
            {
                if(index > 0u)
                {
                    value += ", ";
                }

                const auto &node = tree.at(index);
                value += cpp ? "easyvr::tree_node_t{" : "self.get_design_tree(";
                value += (((quote_utf8(node.at("name").get<string>(), cpp) + ", ") + quote_utf8(node.at("text").get<string>(), cpp)) + ", ") + render_tree(node.value("child_list", json::array()), cpp);
                value += cpp ? "}" : ")";
            }

            return value + (cpp ? "}" : "]");
        }

        string render_image_loader() const
        {
            return ("std::shared_ptr<drawing_image> " + base_name) + R"(::load_design_image(const std::filesystem::path &path, bool icon_mode)
{
    std::ifstream source(easyvr::get_application_directory() / path, std::ios::binary | std::ios::ate);
    easyvr::REQUIRE(source.good(), easyvr::error_key_t::operation_failed);
    auto count = source.tellg();
    easyvr::REQUIRE(count > std::streampos{0}, easyvr::error_key_t::invalid_drawing_image);
    std::vector<uint8_t> data;
    easyvr::REQUIRE((static_cast<uintmax_t>(count) <= static_cast<uintmax_t>(data.max_size())) && (static_cast<uintmax_t>(count) <= static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max())), easyvr::error_key_t::invalid_drawing_image);
    data.resize(static_cast<std::size_t>(count));
    source.seekg(0, std::ios::beg);
    source.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(data.size()));
    easyvr::REQUIRE(source.good(), easyvr::error_key_t::operation_failed);
    return icon_mode ? drawing_image::load_ico(data) : drawing_image::load_memory(data);
}

)";
        }

        static vector<pair<u32string, property_value>> get_ordered_property_list(const node_t &item)
        {
            map<u32string, property_value> ordered(item.node->property_map.get_item_list().begin(), item.node->property_map.get_item_list().end());
            vector<pair<u32string, property_value>> deferred_list;

            if((item.parent == 0u) && (item.type == U"window"))
            {
                ordered.erase(U"visible");
            }

            if((item.type == U"grid") || (item.type == U"listview"))
            {
                for(const auto &name : {U"selected_index", U"scroll_offset", U"horizontal_scroll_offset"})
                {
                    auto found = ordered.find(name);

                    if(found != ordered.end())
                    {
                        deferred_list.push_back(*found);
                        ordered.erase(found);
                    }
                }
            }

            vector<pair<u32string, property_value>> result(ordered.begin(), ordered.end());
            result.insert(result.end(), deferred_list.begin(), deferred_list.end());
            return result;
        }

        static string render_resource(const string &relative, bool icon, bool cpp)
        {
            if(cpp)
            {
                return (("load_design_image(" + quote_path(relative)) + ", ") + (icon ? "true)" : "false)");
            }

            return (((string("native.drawing_image.") + (icon ? "load_ico(" : "load_memory(")) + "(Path(__file__).resolve().parent / ") + quote_utf8(relative, false)) + ").read_bytes())";
        }

        string render_metadata(const node_t &item, bool cpp) const
        {
            string object = get_object(item.node->key, cpp);
            string prefix = cpp ? (object + "->") : (object + ".");
            string result;
            string indent = cpp ? "    " : "        ";
            string suffix = cpp ? ";\n" : "\n";

            if((item.type == U"grid") || (item.type == U"listview"))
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
                        value += ((("{" + quote(text, true)) + ", ") + to_string(width)) + "ull";

                        if(item.type == U"grid")
                        {
                            value += column.editable ? ", true" : ", false";
                        }

                        value += "}";
                    }
                    else
                    {
                        value += ((((((("self.get_design_column(" + quote(text, false)) + ", ") + to_string(width)) + ", ") + (column.editable ? "True" : "False")) + ", ") + ((item.type == U"grid") ? "True" : "False")) + ")";
                    }
                }

                value += cpp ? "}" : "]";
                result += ((((indent + prefix) + "set_column_list(") + value) + ")") + suffix;
            }

            if((item.type == U"grid") || (item.type == U"listview"))
            {
                if(item.type == U"listview")
                {
                    string value = cpp ? "{" : "[";

                    for(size_t row = 0u;row < item.row_list.size();row++)
                    {
                        if(row > 0u)
                        {
                            value += ", ";
                        }

                        value += cpp ? (("{" + to_string(row + size_t{1u})) + "ull, {") : (("self.get_design_row(" + to_string(row + size_t{1u})) + ", [");

                        for(size_t column = 0u;column < item.row_list.at(row).size();column++)
                        {
                            if(column > 0u)
                            {
                                value += ", ";
                            }

                            value += render_cell(item.row_list.at(row).at(column), cpp);
                        }

                        value += cpp ? "}, {}}" : "])";
                    }

                    value += cpp ? "}" : "]";
                    result += ((((indent + prefix) + "set_row_list(") + value) + ")") + suffix;
                }
                else
                {
                    result += (((((indent + prefix) + "set_row_count(") + to_string(item.row_list.size())) + (cpp ? "ull" : "")) + ")") + suffix;

                    for(size_t row = 0u;row < item.row_list.size();row++)
                    {
                        for(size_t column = 0u;column < item.row_list.at(row).size();column++)
                        {
                            result += ((((((((indent + prefix) + "set_cell_value(") + to_string(row)) + (cpp ? "ull, " : ", ")) + to_string(column)) + (cpp ? "ull, " : ", ")) + render_cell(item.row_list.at(row).at(column), cpp)) + ")") + suffix;
                        }
                    }
                }
            }

            if(item.type == U"treeview")
            {
                result += (indent + (cpp ? (((prefix + "set_node_list(") + render_tree(item.tree_list, true)) + ")") : ((prefix + "node_list = ") + render_tree(item.tree_list, false)))) + suffix;
            }

            const u32string RESOURCE_PROPERTY = (item.type == U"image") ? U"image" : U"icon";

            if(item.node->property_map.contains(RESOURCE_PROPERTY) && get_extra<u32string>(*item.node, RESOURCE_PROPERTY).empty())
            {
                result += (indent + prefix) + ((item.type == U"image") ? (cpp ? "set_source({});\n" : "source = None\n") : (cpp ? "set_icon({});\n" : "icon = None\n"));
            }

            if(!item.image_relative.empty())
            {
                string resource = render_resource(item.image_relative, item.type != U"image", cpp);

                if(cpp)
                {
                    result += ((((indent + prefix) + ((item.type == U"image") ? "set_source(" : "set_icon(")) + resource) + ")") + suffix;
                }
                else
                {
                    result += (((indent + prefix) + ((item.type == U"image") ? "source = " : "icon = ")) + resource) + suffix;
                }
            }

            for(const auto &entry : item.button_list)
            {
                const auto &button = *entry.button;
                const auto &variable = entry.variable;
                result += cpp ? (((((indent + "auto ") + variable) + " = std::make_shared<easyvr::toolbar_button>(") + quote(button.name, true)) + ");\n") : ((((indent + variable) + " = native.toolbar_button(") + quote(button.name, false)) + ")\n");
                result += cpp ? ((((indent + variable) + "->set_separator(") + (button.separator ? "true" : "false")) + ");\n") : (((indent + variable) + ".separator = ") + (button.separator ? "True\n" : "False\n"));
                result += cpp ? ((((indent + variable) + "->set_enabled(") + (button.enabled ? "true" : "false")) + ");\n") : (((indent + variable) + ".enabled = ") + (button.enabled ? "True\n" : "False\n"));
                result += cpp ? ((((indent + variable) + "->set_tooltip_text(") + quote(button.tooltip_text, true)) + ");\n") : ((((indent + variable) + ".tooltip_text = ") + quote(button.tooltip_text, false)) + "\n");

                if(!entry.image_relative.empty())
                {
                    auto resource = render_resource(entry.image_relative, true, cpp);
                    result += cpp ? ((((indent + variable) + "->set_icon(") + resource) + ");\n") : ((((indent + variable) + ".icon = ") + resource) + "\n");
                }

                result += ((((indent + prefix) + "button_list.add(") + variable) + ")") + suffix;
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

            if(collection == U"tabpage_list")
            {
                value = cpp ? (((((parent + "->tabpage_list.add(") + child) + ", ") + quote(item.node->collection_text, true)) + ")") : (((((parent + ".tabpage_list.add(") + child) + ", ") + quote(item.node->collection_text, false)) + ")");
            }
            else if(((collection == U"menuitem_list") || (collection == U"item_list")) || (collection == U"submenu"))
            {
                value = cpp ? (((parent + "->item_list.add(") + child) + ")") : (((parent + ".item_list.add(") + child) + ")");
            }
            else if(collection == U"menu")
            {
                value = cpp ? (((parent + "->set_menu(") + child) + ")") : ((parent + ".menu = ") + child);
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
            return option.directory / filesystem::path(convert_str_to_u32str(name));
        }

        string get_entry_stem() const
        {
            string entry = MAIN_ENTRY_NAME;

            while((entry == file_stem) || (entry == base_file_stem))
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

    public:
        implementation(const design_document &document, const design_export_option_t &option) : document(document), option(option)
        {
            if(option.directory.empty())
            {
                throw designer_error(U"designer_export_path", "!directory.empty()");
            }

            class_name = get_identifier(option.class_name);
            file_stem = option.file_stem.empty() ? class_name : convert_u32str_to_str(option.file_stem);
            filesystem::path filename(convert_str_to_u32str(file_stem));

            if(((filename.has_parent_path() || filename.has_root_name()) || ((file_stem == ".") || (file_stem == ".."))) || (option.file_stem.find_first_of(U"\"<>|:*?\\/\r\n\t") != u32string::npos))
            {
                throw designer_error(U"designer_export_path", "file_stem_is_a_filename");
            }

            base_name = option.create_user_file ? (class_name + "_design") : class_name;
            base_file_stem = option.create_user_file ? base_name : file_stem;
            prepare_node(document.get_root(), 0u);

            for(const auto &item : node_list)
            {
                for(const auto &[name, value] : item.node->property_map.get_item_list())
                {
                    if(!is_extra(name))
                    {
                        render_value(design_serialization::encode_property(value), true);
                    }
                }
            }
        }

        design_export_result_t export_python()
        {
            string code = ("from pathlib import Path\nfrom easyvr.driver.ipc.native_module import engine_interface_native as native\n\nclass " + base_name) + "(native.window):\n    def __init__(self, name = None):\n        super().__init__(";
            code += quote(document.get_root().name, false) + " if (name is None) else name)\n";

            for(const auto &item : node_list)
            {
                if(item.parent != 0u)
                {
                    code += ((((("        self." + item.variable) + " = native.") + convert_u32str_to_str(item.type)) + "(") + quote(item.node->name, false)) + ")\n";
                }
            }

            for(const auto &item : node_list)
            {
                code += render_attachment(item, false);
            }

            for(const auto &item : node_list)
            {
                code += render_metadata(item, false);
                auto ordered = get_ordered_property_list(item);

                for(const auto &[name, value] : ordered)
                {
                    if(!is_extra(name))
                    {
                        if(is_internal_offset(name))
                        {
                            code += ((((("        native._control_access.set_property_container(" + get_object(item.node->key, false)) + ", native.property_container({") + quote(name, false)) + ": ") + render_value(design_serialization::encode_property(value), false)) + "}))\n";
                        }
                        else
                        {
                            code += ((((("        " + get_object(item.node->key, false)) + ".") + convert_u32str_to_str(name)) + " = ") + render_value(design_serialization::encode_property(value), false)) + "\n";
                        }
                    }
                }
            }

            for(const auto &item : node_list)
            {
                for(const auto &[event, handler] : item.node->event_handler_map)
                {
                    code += ((((("        " + get_object(item.node->key, false)) + ".") + convert_u32str_to_str(event)) + " += self.") + handler_map.at(handler)) + "\n";
                }
            }

            code += "\n    @staticmethod\n    def get_design_column(text, width, editable, grid):\n        value = native.grid_column() if grid else native.listview_column()\n        value.text = text\n        value.width = width\n\n        if grid:\n            value.editable = editable\n\n        return value\n\n    @staticmethod\n    def get_design_row(key, cell_list):\n        value = native.listview_row()\n        value.id = key\n        value.cell_list = cell_list\n        return value\n\n    @staticmethod\n    def get_design_tree(name, text, child_list):\n        value = native.tree_node()\n        value.name = name\n        value.text = text\n        value.child_list = child_list\n        return value";

            for(const auto &[name, handler] : handler_map)
            {
                static_cast<void>(name);
                code += ("\n\n    def " + handler) + "(self, event):\n        pass";
            }

            string user = ((((((("from " + base_name) + " import ") + base_name) + "\n\nclass ") + class_name) + "(") + base_name) + "):\n    def __init__(self, name = None):\n        super().__init__(name)";

            for(const auto &[name, handler] : handler_map)
            {
                static_cast<void>(name);
                user += ("\n\n    def " + handler) + "(self, event):\n        pass";
            }

            filesystem::create_directories(option.directory);
            write_resource();
            write_file(base_file_stem + ".py", code, true);

            if(option.create_user_file)
            {
                write_file(file_stem + ".py", user, false);
            }

            if(option.create_project)
            {
                string main = "from pathlib import Path\nimport runpy\nimport easyvr";
                main += "\n\ndef main():\n    easyvr.set_session_name(" + quote(document.get_root().name, false);
                main += ")\n    component = runpy.run_path(str(Path(__file__).with_name(" + quote(convert_str_to_u32str(file_stem + ".py"), false);
                main += ")))[" + quote(convert_str_to_u32str(class_name), false);
                main += "]\n    item = component";
                main += "()\n    item.show()\n    easyvr.run(" + quote(document.get_root().name, false);
                main += ")\n\nif __name__ == \"__main__\":\n    main()";
                auto entry_stem = get_entry_stem();
                write_file(entry_stem + ".py", main, false);
                write_file("requirements.txt", "", false);
                json manifest{{"name", json{{"en", convert_u32str_to_str(document.get_root().name)}}}, {"launch", json{{"runtime", "python"}, {"module", entry_stem}, {"working_directory", "."}, {"python_path_list", json::array({"."})}}}};
                write_file("app.easyvr", design_serialization::format_json(manifest), false);
            }

            return output;
        }

        design_export_result_t export_cpp()
        {
            set<string> type_set{"window"};
            string member;
            string constructor;

            for(const auto &item : node_list)
            {
                type_set.insert(convert_u32str_to_str(item.type));

                if(!item.button_list.empty())
                {
                    type_set.insert("toolbar_button");
                }

                if(item.parent != 0u)
                {
                    string type = convert_u32str_to_str(item.type);
                    member += ((("        std::shared_ptr<easyvr::" + type) + "> ") + item.variable) + ";\n";
                    constructor += ((((("    " + item.variable) + " = std::make_shared<easyvr::") + type) + ">(") + quote(item.node->name, true)) + ");\n";
                }
            }

            for(const auto &item : node_list)
            {
                constructor += render_attachment(item, true);
            }

            for(const auto &item : node_list)
            {
                constructor += render_metadata(item, true);
                auto ordered = get_ordered_property_list(item);

                for(const auto &[name, value] : ordered)
                {
                    if(!is_extra(name))
                    {
                        if(is_internal_offset(name))
                        {
                            constructor += ((((("    easyvr::control_access::set_" + convert_u32str_to_str(name)) + "(*") + get_object(item.node->key, true)) + ", ") + render_value(design_serialization::encode_property(value), true)) + ");\n";
                        }
                        else
                        {
                            constructor += ((((("    " + get_object(item.node->key, true)) + "->set_") + convert_u32str_to_str(name)) + "(") + render_value(design_serialization::encode_property(value), true)) + ");\n";
                        }
                    }
                }
            }

            string destructor;

            for(const auto &item : node_list)
            {
                for(const auto &[event, handler] : item.node->event_handler_map)
                {
                    string object = get_object(item.node->key, true);
                    constructor += ((((("\n    " + object) + "->") + convert_u32str_to_str(event)) + " += [this](easyvr::control_base &source, easyvr::event_data_t &event)\n    {\n        ") + handler_map.at(handler)) + "(source, event);\n    };\n";
                    destructor += ((("    " + object) + "->") + convert_u32str_to_str(event)) + ".clear();\n";
                }
            }

            string header = "#pragma once\n\n";

            for(const auto &type : type_set)
            {
                header += ("#include \"easyvr/control/" + type) + ".h\"\n";
            }

            header += (("#include <filesystem>\n#include <memory>\n#include <string>\n\nclass drawing_image;\n\nclass " + base_name) + " : public easyvr::window\n{\n    private:\n        static std::shared_ptr<drawing_image> load_design_image(const std::filesystem::path &path, bool icon_mode);\n\n    protected:\n") + member;
            string implementation = ("#include \"" + base_file_stem) + ".h\"\n#include \"drawing_image.h\"\n#include \"driver/process/application_environment.h\"\n#include \"easyvr/common/error.h\"\n#include \"easyvr/internal/control_access.h\"\n#include <cstddef>\n#include <cstdint>\n#include <filesystem>\n#include <fstream>\n#include <limits>\n#include <list>\n#include <optional>\n#include <set>\n#include <vector>\n\n";
            implementation += render_image_loader();
            implementation += (((base_name + "::") + base_name) + "(const std::u32string &name) : easyvr::window(name)\n{\n") + constructor;
            implementation += ((("}\n\n" + base_name) + "::~") + base_name) + "()\n{\n";
            implementation += destructor + "}";
            string user_header = ((((("#pragma once\n\n#include \"" + base_name) + ".h\"\n\nclass ") + class_name) + " : public ") + base_name) + "\n{\n    protected:\n";
            string user_source = ((((((("#include \"" + file_stem) + ".h\"\n\n") + class_name) + "::") + class_name) + "(const std::u32string &name) : ") + base_name) + "(name)\n{\n}";

            for(const auto &[name, handler] : handler_map)
            {
                static_cast<void>(name);
                header += ("        virtual void " + handler) + "(easyvr::control_base &source, easyvr::event_data_t &event);\n";
                user_header += ("        void " + handler) + "(easyvr::control_base &source, easyvr::event_data_t &event) override;\n";
                string body = "(easyvr::control_base &source, easyvr::event_data_t &event)\n{\n    static_cast<void>(source);\n    static_cast<void>(event);\n}";
                implementation += ((("\n\nvoid " + base_name) + "::") + handler) + body;
                user_source += ((("\n\nvoid " + class_name) + "::") + handler) + body;
            }

            header += ("\n    public:\n        static constexpr char32_t DEFAULT_NAME[] = " + quote(document.get_root().name, true, false)) + ";\n\n";
            header += ((("        explicit " + base_name) + "(const std::u32string &name = DEFAULT_NAME);\n        ~") + base_name) + "() override;\n};";
            user_header += ((("\n    public:\n        explicit " + class_name) + "(const std::u32string &name = ") + base_name) + "::DEFAULT_NAME);\n};";
            filesystem::create_directories(option.directory);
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
                string main = "#include \"" + file_stem;
                main += ".h\"\n#include \"easyvr/application.h\"\n#include <memory>\n\nint main()\n{\n    easyvr::set_session_name(" + quote(document.get_root().name, true);
                main += ");\n    auto item = std::make_shared<" + class_name;
                main += ">();\n    item->show();\n    easyvr::run(" + quote(document.get_root().name, true);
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
                cmake << "cmake_minimum_required(VERSION 3.24)\n";
                ((cmake << "project(") << class_name) << " LANGUAGES CXX)\n";
                ((((((cmake << "set(EASYVR_SDK_SOURCE [") << bracket) << "[") << sdk) << "]") << bracket) << "] CACHE PATH \"\")\n";
                cmake << "include(\"${EASYVR_SDK_SOURCE}/engine_interface/cmake/EngineInterfaceApplication.cmake\")\n";
                (((((cmake << "add_executable(") << class_name) << " ") << get_cmake_argument(entry_stem + ".cpp")) << " ") << get_cmake_argument(base_file_stem + ".cpp");

                if(option.create_user_file)
                {
                    (cmake << " ") << get_cmake_argument(file_stem + ".cpp");
                }

                cmake << ")\n";
                ((cmake << "easyvr_link_selected_api(") << class_name) << ")\n";
                ((cmake << "easyvr_deploy_runtime(") << class_name) << " \"${EASYVR_API_LINK_SHARED}\")\n";
                ((cmake << "target_compile_options(") << class_name) << " PRIVATE /utf-8 /EHsc)\n";
                ((((cmake << "add_custom_command(TARGET ") << class_name) << " POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different \"${CMAKE_CURRENT_SOURCE_DIR}/app.easyvr\" \"$<TARGET_FILE_DIR:") << class_name) << ">/app.easyvr\")\n";
                cmake << "if(EXISTS \"${CMAKE_CURRENT_SOURCE_DIR}/resources\")\n";
                ((((cmake << "    add_custom_command(TARGET ") << class_name) << " POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory \"${CMAKE_CURRENT_SOURCE_DIR}/resources\" \"$<TARGET_FILE_DIR:") << class_name) << ">/resources\")\n";
                cmake << "endif()";
                write_file("CMakeLists.txt", cmake.str(), false);
                json manifest{{"name", json{{"en", convert_u32str_to_str(document.get_root().name)}}}, {"launch", json{{"runtime", "native"}, {"executable", class_name + ".exe"}}}};
                write_file("app.easyvr", design_serialization::format_json(manifest), false);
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