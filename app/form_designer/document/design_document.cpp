#include "design_document.h"
#include "../driver/design_file.h"
#include "design_serialization.h"
#include "../designer_error.h"
#include "easyvr/common/text_encoding.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <exception>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>
#include <unordered_map>
#include <variant>

using namespace std;
using namespace easyvr;

class design_document::implementation
{
    private:
        friend class design_document;
        design_node_t root;
        uint64_t next_key = 2u;
        vector<design_node_t> undo_list;
        vector<design_node_t> redo_list;
        optional<design_node_t> transaction;
        json saved_root;
        filesystem::path path;

        template <typename node_type>
        static node_type *find_node(node_type &node, uint64_t key)
        {
            if(node.key == key)
            {
                return &node;
            }

            for(auto &child : node.child_list)
            {
                if(auto found = find_node(child, key))
                {
                    return found;
                }
            }

            return nullptr;
        }

        static design_node_t *find_parent(design_node_t &node, uint64_t key)
        {
            for(auto &child : node.child_list)
            {
                if(child.key == key)
                {
                    return &node;
                }

                if(auto found = find_parent(child, key))
                {
                    return found;
                }
            }

            return nullptr;
        }

        design_node_t &get_node(uint64_t key)
        {
            auto node = find_node(root, key);

            if(node == nullptr)
            {
                throw designer_error(U"designer_key", "node_key_is_valid_and_unique");
            }

            return *node;
        }

        static void validate_tree_node_list(const vector<tree_node_t> &node_list, set<u32string> &name_set)
        {
            for(const auto &node : node_list)
            {
                validate_name(node.name);

                if(!name_set.insert(node.name).second)
                {
                    throw designer_error(U"designer_duplicate_name", "tree node name is unique");
                }

                validate_tree_node_list(node.child_list, name_set);
            }
        }

        static void validate_tree(const design_node_t &root)
        {
            set<uint64_t> key_set;

            function<void(const design_node_t &, size_t)> validate_node = [&](const design_node_t &node, size_t depth)
            {
                if((node.key == 0u) || !key_set.insert(node.key).second)
                {
                    throw designer_error(U"designer_key", "node_key_is_valid_and_unique");
                }

                validate_name(node.name);

                if(node.type.empty() || any_of(node.type.begin(), node.type.end(), [](char32_t character)
                {
                    return !((((character >= U'a') && (character <= U'z')) || ((character >= U'0') && (character <= U'9'))) || (character == U'_'));

                }))
                {
                    throw designer_error(U"designer_type", "type_is_native_identifier");
                }

                if(((((((depth > 0u) && (node.collection_name != U"control_list")) && (node.collection_name != U"tabpage_list")) && (node.collection_name != U"menu")) && (node.collection_name != U"menuitem_list")) && (node.collection_name != U"item_list")) && (node.collection_name != U"submenu"))
                {
                    throw designer_error(U"designer_collection", "collection_name_is_supported");
                }

                set<pair<u32string, u32string>> name_set;

                for(const auto &child : node.child_list)
                {
                    if(!name_set.emplace(child.collection_name, child.name).second)
                    {
                        throw designer_error(U"designer_name", "name_is_unique_in_collection");
                    }

                    validate_node(child, depth + size_t{1u});
                }

                if(!node.node_list.empty())
                {
                    if(node.type != U"treeview")
                    {
                        throw designer_error(U"designer_type", "node_list belongs to treeview");
                    }

                    set<u32string> tree_name_set;
                    validate_tree_node_list(node.node_list, tree_name_set);
                }

                if(!node.button_list.empty())
                {
                    if(node.type != U"toolbar")
                    {
                        throw designer_error(U"designer_type", "button_list belongs to toolbar");
                    }

                    set<u32string> button_name_set;

                    for(const auto &button : node.button_list)
                    {
                        validate_name(button.name);

                        if(!button_name_set.insert(button.name).second)
                        {
                            throw designer_error(U"designer_duplicate_name", "toolbar button name is unique");
                        }
                    }
                }

                if(!node.column_list.empty() || !node.row_list.empty())
                {
                    if((node.type != U"grid") && (node.type != U"listview"))
                    {
                        throw designer_error(U"designer_type", "table data belongs to grid or listview");
                    }

                    uint64_t total = 0u;

                    for(const auto &column : node.column_list)
                    {
                        if((column.width == 0u) || (column.width > (static_cast<uint64_t>(numeric_limits<int64_t>::max()) - total)))
                        {
                            throw designer_error(U"designer_column_width", "column width is positive and representable");
                        }

                        total += column.width;
                    }

                    for(const auto &row : node.row_list)
                    {
                        if(row.size() > node.column_list.size())
                        {
                            throw designer_error(U"designer_collection", "row fits column list");
                        }

                        for(const auto &cell : row)
                        {
                            if((node.type == U"listview") && !holds_alternative<u32string>(cell))
                            {
                                throw designer_error(U"designer_property_type", "listview cell is text");
                            }

                            if(holds_alternative<double>(cell) && !isfinite(get<double>(cell)))
                            {
                                throw designer_error(U"designer_property_type", "grid number is finite");
                            }
                        }
                    }
                }

                for(const auto &[name, value] : node.property_map.get_item_list())
                {
                    validate_name(name);
                    design_serialization::encode_property(value);
                }

                for(const auto &[event, handler] : node.event_handler_map)
                {
                    if((!event.starts_with(U"on_") || (event.size() <= 3u)) || any_of(event.begin(), event.end(), [](char32_t character)
                    {
                        return !((((character >= U'a') && (character <= U'z')) || ((character >= U'0') && (character <= U'9'))) || (character == U'_'));

                    }))
                    {
                        throw designer_error(U"designer_event", "event_name_is_native_identifier");
                    }

                    validate_name(handler);
                }
            };

            if(root.type != U"window")
            {
                throw designer_error(U"designer_root", "root.type == window");
            }

            validate_node(root, 0u);
        }

        template <typename callback_type>
        void mutate(callback_type callback)
        {
            design_node_t before = root;

            try
            {
                callback();
                validate_tree(root);
            }
            catch(...)
            {
                root = move(before);
                throw;
            }

            if(design_serialization::encode_node(before) == design_serialization::encode_node(root))
            {
                return;
            }

            if(!transaction)
            {
                undo_list.push_back(move(before));
                redo_list.clear();
            }
        }

        void require_no_transaction() const
        {
            if(transaction)
            {
                throw designer_error(U"designer_transaction", "transaction_state_is_valid");
            }
        }

        void save_document(const filesystem::path &requested_path, bool move_source)
        {
            require_no_transaction();
            filesystem::path target = move_source ? filesystem::absolute(requested_path).lexically_normal() : design_file::get_actual_path(requested_path);
            auto extension = target.extension().u32string();

            ranges::transform(extension, extension.begin(), [](char32_t character)
            {
                return ((character >= U'A') && (character <= U'Z')) ? static_cast<char32_t>(character + (U'a' - U'A')) : character;
            });

            if(extension != U".easyvrui")
            {
                throw designer_error(U"designer_extension", "target.extension() == .easyvrui");
            }

            auto name = convert_wstr_to_u32str(target.stem().wstring());
            validate_name(name);
            auto next_root = root;
            next_root.name = name;
            implementation::validate_tree(next_root);
            json saved = design_serialization::encode_node(next_root);
            json description{{"format", "easyvrui"}, {"next_key", next_key}, {"root", saved}};
            auto next_undo_list = undo_list;
            auto next_redo_list = redo_list;

            for(auto *history : {&next_undo_list, &next_redo_list})
            {
                for(auto &entry : *history)
                {
                    entry.name = name;
                }
            }

            auto text = design_serialization::format_json(description);

            if(move_source)
            {
                if(path.empty())
                {
                    throw designer_error(U"designer_io", "!path.empty()");
                }

                design_file::move_text(path, target, text);
            }
            else
            {
                design_file::write_text(target, text);
            }

            root = move(next_root);
            undo_list = move(next_undo_list);
            redo_list = move(next_redo_list);
            saved_root = move(saved);
            path = move(target);
        }

        json get_description() const
        {
            return json{{"format", "easyvrui"}, {"next_key", next_key}, {"root", design_serialization::encode_node(root)}};
        }

        void load_description(const json &value)
        {
            require_no_transaction();

            if(value.at("format") != "easyvrui")
            {
                throw designer_error(U"designer_format", "format == easyvrui");
            }

            design_node_t next_root = design_serialization::decode_node(value.at("root"));
            validate_tree(next_root);
            uint64_t maximum = 0u;

            function<void(const design_node_t &)> find_maximum = [&](const design_node_t &node)
            {
                maximum = max(maximum, node.key);

                for(const auto &child : node.child_list)
                {
                    find_maximum(child);
                }
            };

            find_maximum(next_root);
            uint64_t next = get<uint64_t>(design_serialization::decode_property(json{{"type", "uint64"}, {"value", value.at("next_key")}}));

            if(next <= maximum)
            {
                throw designer_error(U"designer_key", "next > maximum");
            }

            json clean = design_serialization::encode_node(next_root);
            root = move(next_root);
            next_key = next;
            saved_root = move(clean);
            undo_list.clear();
            redo_list.clear();
        }

    public:
        explicit implementation(const u32string &name)
        {
            root.key = 1u;
            root.type = U"window";
            root.name = name;
            root.collection_name.clear();
            validate_tree(root);
            saved_root = design_serialization::encode_node(root);
        }
};

design_document::design_document(const u32string &name) : state(make_unique<implementation>(name))
{
}

design_document::~design_document() = default;

const design_node_t &design_document::get_root() const
{
    return state->root;
}

const design_node_t &design_document::get_node(uint64_t key) const
{
    return state->get_node(key);
}

bool design_document::contains_node(uint64_t key) const
{
    return implementation::find_node(state->root, key) != nullptr;
}

uint64_t design_document::get_parent_key(uint64_t key) const
{
    state->get_node(key);
    auto parent = implementation::find_parent(state->root, key);
    return (parent == nullptr) ? 0u : parent->key;
}

uint64_t design_document::add_control(uint64_t parent_key, const u32string &type, const u32string &name, const u32string &collection_name, const u32string &collection_text)
{
    if(state->next_key == numeric_limits<uint64_t>::max())
    {
        throw designer_error(U"designer_key", "node_key_is_valid_and_unique");
    }

    uint64_t key = state->next_key++;

    state->mutate([&]()
    {
        design_node_t node;
        node.key = key;
        node.type = type;
        node.name = name;
        node.collection_name = collection_name;
        node.collection_text = collection_text;
        state->get_node(parent_key).child_list.push_back(move(node));
    });

    return key;
}

void design_document::remove_node(uint64_t key)
{
    state->mutate([&]()
    {
        state->get_node(key);
        auto parent = implementation::find_parent(state->root, key);

        if(parent == nullptr)
        {
            throw designer_error(U"designer_root", "root.type == window");
        }

        erase_if(parent->child_list, [key](const design_node_t &node)
        {
            return node.key == key;
        });
    });
}

void design_document::rename_node(uint64_t key, const u32string &name)
{
    if(key == state->root.key)
    {
        throw designer_error(U"designer_name", "root.name == path.stem()");
    }

    state->mutate([&]()
    {
        state->get_node(key).name = name;
    });
}

void design_document::set_node_list(uint64_t key, vector<tree_node_t> value)
{
    state->mutate([&]()
    {
        auto &node = state->get_node(key);

        if(node.type != U"treeview")
        {
            throw designer_error(U"designer_type", "node.type == treeview");
        }

        node.node_list = move(value);
    });
}

void design_document::set_button_list(uint64_t key, vector<design_toolbar_button_t> value)
{
    state->mutate([&]()
    {
        auto &node = state->get_node(key);

        if(node.type != U"toolbar")
        {
            throw designer_error(U"designer_type", "node.type == toolbar");
        }

        node.button_list = move(value);
    });
}

void design_document::set_column_list(uint64_t key, vector<grid_column_t> value)
{
    state->mutate([&]()
    {
        auto &node = state->get_node(key);

        if((node.type != U"grid") && (node.type != U"listview"))
        {
            throw designer_error(U"designer_type", "column_list belongs to a table");
        }

        node.column_list = move(value);

        for(auto &row : node.row_list)
        {
            if(row.size() > node.column_list.size())
            {
                row.resize(node.column_list.size());
            }
        }
    });
}

void design_document::set_row_list(uint64_t key, vector<vector<grid_value_t>> value)
{
    state->mutate([&]()
    {
        auto &node = state->get_node(key);

        if((node.type != U"grid") && (node.type != U"listview"))
        {
            throw designer_error(U"designer_type", "row_list belongs to a table");
        }

        node.row_list = move(value);
    });
}

void design_document::set_property(uint64_t key, const u32string &name, property_value value)
{
    if(name == U"name")
    {
        if(!holds_alternative<u32string>(value))
        {
            throw designer_error(U"designer_name", "name_is_unique_in_collection");
        }

        rename_node(key, get<u32string>(value));
        return;
    }

    if(((name == U"id") || (name == U"type")) || (name == U"key"))
    {
        throw designer_error(U"designer_property", "property_is_mutable");
    }

    if(state->transaction)
    {
        validate_name(name);
        json encoded = design_serialization::encode_property(value);
        auto &property_map = state->get_node(key).property_map;

        if(property_map.contains(name) && (design_serialization::encode_property(property_map.get_value(name)) == encoded))
        {
            return;
        }

        property_container next = property_map;
        next.remove(name);
        next.insert(name, move(value));
        property_map = move(next);
        return;
    }

    state->mutate([&]()
    {
        auto &property_map = state->get_node(key).property_map;
        property_map.remove(name);
        property_map.insert(name, move(value));
    });
}

void design_document::remove_property(uint64_t key, const u32string &name)
{
    if(state->transaction)
    {
        state->get_node(key).property_map.remove(name);
        return;
    }

    state->mutate([&]()
    {
        state->get_node(key).property_map.remove(name);
    });
}

void design_document::set_collection_text(uint64_t key, const u32string &text)
{
    state->mutate([&]()
    {
        state->get_node(key).collection_text = text;
    });
}

void design_document::set_event_handler(uint64_t key, const u32string &event_name, const u32string &handler_name)
{
    if(handler_name.empty())
    {
        remove_event_handler(key, event_name);
        return;
    }

    u32string event = event_name.starts_with(U"on_") ? event_name : (U"on_" + event_name);

    state->mutate([&]()
    {
        state->get_node(key).event_handler_map.insert_or_assign(event, handler_name);
    });
}

void design_document::remove_event_handler(uint64_t key, const u32string &event_name)
{
    u32string event = event_name.starts_with(U"on_") ? event_name : (U"on_" + event_name);

    state->mutate([&]()
    {
        state->get_node(key).event_handler_map.erase(event);
    });
}

void design_document::move_node(uint64_t key, uint64_t parent_key, const u32string &collection_name, size_t index)
{
    u32string target_collection = collection_name;

    state->mutate([&]()
    {
        auto &node = state->get_node(key);
        state->get_node(parent_key);
        auto parent = implementation::find_parent(state->root, key);

        if((parent == nullptr) || (implementation::find_node(node, parent_key) != nullptr))
        {
            throw designer_error(U"designer_move", "parent_is_not_a_descendant");
        }

        design_node_t moved = node;

        erase_if(parent->child_list, [key](const design_node_t &child)
        {
            return child.key == key;
        });

        auto &target = state->get_node(parent_key);
        moved.collection_name = target_collection;
        size_t position = min(index, target.child_list.size());
        target.child_list.insert(target.child_list.begin() + static_cast<ptrdiff_t>(position), move(moved));
    });
}

void design_document::begin_transaction()
{
    state->require_no_transaction();
    state->transaction = state->root;
}

bool design_document::commit_transaction()
{
    if(!state->transaction)
    {
        throw designer_error(U"designer_transaction", "transaction_state_is_valid");
    }

    bool changed = design_serialization::encode_node(*state->transaction) != design_serialization::encode_node(state->root);

    if(changed)
    {
        state->undo_list.push_back(move(*state->transaction));
        state->redo_list.clear();
    }

    state->transaction.reset();
    return changed;
}

void design_document::rollback_transaction()
{
    if(!state->transaction)
    {
        throw designer_error(U"designer_transaction", "transaction_state_is_valid");
    }

    state->root = move(*state->transaction);
    state->transaction.reset();
}

bool design_document::get_transaction_active() const
{
    return state->transaction.has_value();
}

bool design_document::get_can_undo() const
{
    return !state->undo_list.empty() && !state->transaction;
}

bool design_document::get_can_redo() const
{
    return !state->redo_list.empty() && !state->transaction;
}

bool design_document::undo()
{
    state->require_no_transaction();

    if(state->undo_list.empty())
    {
        return false;
    }

    state->redo_list.push_back(state->root);
    state->root = move(state->undo_list.back());
    state->undo_list.pop_back();
    return true;
}

bool design_document::redo()
{
    state->require_no_transaction();

    if(state->redo_list.empty())
    {
        return false;
    }

    state->undo_list.push_back(state->root);
    state->root = move(state->redo_list.back());
    state->redo_list.pop_back();
    return true;
}

bool design_document::get_dirty() const
{
    return design_serialization::encode_node(state->root) != state->saved_root;
}

const filesystem::path &design_document::get_path() const
{
    return state->path;
}

string design_document::get_json_text() const
{
    return design_serialization::format_json(state->get_description());
}

void design_document::load_json_text(const string &text)
{
    try
    {
        state->load_description(json::parse(text));
        state->path.clear();
    }
    catch(const designer_error &)
    {
        throw;
    }
    catch(const exception &)
    {
        throw designer_error(U"designer_format", "json::parse(text)");
    }
}

void design_document::save(const filesystem::path &path)
{
    state->save_document(path, false);
}

void design_document::move_file(const filesystem::path &path)
{
    state->save_document(path, true);
}

void design_document::load(const filesystem::path &path)
{
    try
    {
        filesystem::path target = design_file::get_actual_path(path);
        json description = json::parse(design_file::read_text(target));
        auto name = convert_wstr_to_u32str(target.stem().wstring());
        validate_name(name);
        description.at("root").at("name") = convert_u32str_to_str(name);
        state->load_description(description);
        state->path = move(target);
    }
    catch(const designer_error &)
    {
        throw;
    }
    catch(const exception &)
    {
        throw designer_error(U"designer_format", "load_description(json::parse(read_text(path)))");
    }
}