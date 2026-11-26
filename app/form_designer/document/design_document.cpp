#include "design_document.h"
#include "../design_property_map.h"
#include <json.hpp>
#include "../application_support.h"
#include "../driver/design_file.h"
#include "design_serialization.h"
#include "../export/design_schema.h"
#include "../designer_error.h"
#include <easyvrui.h>
#include <algorithm>
#include <fstream>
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
using namespace easyvrui;

class design_document::implementation
{
    private:
        friend class design_document;
        design_node_t root;
        uint64_t next_key = 2u;
        vector<design_node_t> undo_list;
        vector<design_node_t> redo_list;
        optional<design_node_t> transaction;
        nlohmann::json saved_root;
        filesystem::path path;
        optional<design_file_fingerprint_t> disk_fingerprint;
        bool disk_missing = false;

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

        static uint64_t get_selected_page_key(const design_node_t &node)
        {
            if((node.type == U"tabcontrol") && node.property_map.contains(U"selected_index"))
            {
                auto index = node.property_map.get_property<int64_t>(U"selected_index");

                if((index >= 0) && (static_cast<size_t>(index) < node.child_list.size()))
                {
                    return node.child_list[static_cast<size_t>(index)].key;
                }
            }

            return 0u;
        }

        static void restore_selected_page(design_node_t &node, uint64_t page_key)
        {
            if(page_key != 0u)
            {
                auto page = ranges::find(node.child_list, page_key, &design_node_t::key);
                int64_t index = (page == node.child_list.end()) ? int64_t{-1} : static_cast<int64_t>(page - node.child_list.begin());
                node.property_map.remove(U"selected_index");
                node.property_map.insert(U"selected_index", index);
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

                validate_design_name(node.name);

                if((depth > 0u) && (design_schema::get_control_registration(node.type).node_type == designer_node_type_t::surface))
                {
                    throw designer_error(U"designer_type", "window_is_document_root");
                }

                if(node.type.empty() || any_of(node.type.begin(), node.type.end(), [](char32_t character)
                {
                    return !((((character >= U'a') && (character <= U'z')) || ((character >= U'0') && (character <= U'9'))) || (character == U'_'));

                }))
                {
                    throw designer_error(U"designer_type", "type_is_native_identifier");
                }

                if(((depth > 0u) && (node.collection_name != U"control_list")) && (node.collection_name != U"page_list"))
                {
                    throw designer_error(U"designer_collection", "collection_name_is_supported");
                }

                set<pair<u32string, u32string>> name_set;

                for(const auto &child : node.child_list)
                {
                    const auto &registration = design_schema::get_control_registration(node.type);
                    auto child_role = design_schema::get_control_registration(child.type).node_type;
                    bool compatible_type = false;

                    if(registration.node_type == designer_node_type_t::page_container)
                    {
                        compatible_type = child.type == registration.default_child_type;
                    }
                    else if(registration.node_type == designer_node_type_t::menu)
                    {
                        compatible_type = child.type == U"menuitem";
                    }
                    else
                    {
                        bool container = (registration.node_type != designer_node_type_t::control) || (((node.type == U"panel") || (node.type == U"scrollpanel")) || (node.type == U"splitter"));
                        compatible_type = container && (((child_role == designer_node_type_t::control) || (child_role == designer_node_type_t::page_container)) || ((registration.node_type == designer_node_type_t::surface) && (child.type == U"menubar")));
                    }

                    if((child.collection_name != registration.collection_name) || !compatible_type)
                    {
                        throw designer_error(U"designer_collection", "collection_name_matches_container");
                    }

                    if(!name_set.emplace(child.collection_name, child.name).second)
                    {
                        throw designer_error(U"designer_name", "name_is_unique_in_collection");
                    }

                    validate_node(child, depth + size_t{1u});
                }

                if(!node.node_list.empty())
                {
                    if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::tree)
                    {
                        throw designer_error(U"designer_type", "node_list belongs to treeview");
                    }

                    set<u32string> tree_name_set;
                }

                if(!node.button_list.empty())
                {
                    if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::toolbar)
                    {
                        throw designer_error(U"designer_type", "button_list belongs to toolbar");
                    }

                    set<u32string> button_name_set;

                    for(const auto &button : node.button_list)
                    {
                        validate_design_name(button.name);

                        if(!button_name_set.insert(button.name).second)
                        {
                            throw designer_error(U"designer_duplicate_name", "toolbar button name is unique");
                        }
                    }
                }

                if(!node.column_list.empty() || !node.row_list.empty())
                {
                    if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::table)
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
                            if(((design_schema::get_control_registration(node.type).content_type == designer_content_type_t::table) && design_schema::get_control_registration(node.type).text_cell_only) && !holds_alternative<u32string>(cell))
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

                design_serialization::validate_property_map(node);

                if((node.type == U"tabcontrol") && node.property_map.contains(U"selected_index"))
                {
                    auto index = node.property_map.get_property<int64_t>(U"selected_index");

                    if((index < int64_t{-1}) || ((index >= 0) && (static_cast<size_t>(index) >= node.child_list.size())))
                    {
                        throw designer_error(U"designer_property_value", "selected_index is -1 or identifies an existing tab page");
                    }
                }
            };

            if(design_schema::get_control_registration(root.type).node_type != designer_node_type_t::surface)
            {
                throw designer_error(U"designer_root", "root.type is a window type");
            }

            validate_node(root, 0u);
        }

        template <typename callback_type>
        void mutate(callback_type callback)
        {
            design_node_t before = root;
            bool changed = false;

            try
            {
                callback();
                validate_tree(root);
                changed = design_serialization::encode_node(before) != design_serialization::encode_node(root);
            }
            catch(...)
            {
                root = move(before);
                throw;
            }

            if(!changed)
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

        void save_document(const filesystem::path &requested_path, bool move_source, const design_file_fingerprint_t *expected)
        {
            require_no_transaction();
            filesystem::path target = move_source ? filesystem::absolute(requested_path).lexically_normal() : design_file::get_actual_path(requested_path);
            auto extension = target.extension().u32string();

            ranges::transform(extension, extension.begin(), [](char32_t character)
            {
                return ((character >= U'A') && (character <= U'Z')) ? static_cast<char32_t>(character + (U'a' - U'A')) : character;
            });

            if(extension != U".easyvruifrm")
            {
                throw designer_error(U"designer_extension", "target.extension() == .easyvruifrm");
            }

            auto name = form_designer_support::convert_wstr_to_u32str(target.stem().wstring());
            validate_design_name(name);
            auto next_root = root;
            next_root.name = name;
            implementation::validate_tree(next_root);
            nlohmann::json saved = design_serialization::encode_node(next_root);
            nlohmann::json description{{"format", "easyvruifrm"}, {"next_key", next_key}, {"root", saved}};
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
            design_file_fingerprint_t written;

            if(move_source)
            {
                if(path.empty())
                {
                    throw designer_error(U"designer_io", "!path.empty()");
                }

                design_file::move_text(path, target, text, &written, expected);
            }
            else
            {
                design_file::write_text(target, text, true, &written, expected);
            }

            root = move(next_root);
            undo_list = move(next_undo_list);
            redo_list = move(next_redo_list);
            saved_root = move(saved);
            path = move(target);
            disk_fingerprint = written;
            disk_missing = false;
        }

        nlohmann::json get_description() const
        {
            return nlohmann::json{{"format", "easyvruifrm"}, {"next_key", next_key}, {"root", design_serialization::encode_node(root)}};
        }

        void load_description(const nlohmann::json &value)
        {
            require_no_transaction();

            if(value.at("format") != "easyvruifrm")
            {
                throw designer_error(U"designer_format", "format == easyvruifrm");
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
            uint64_t next = get<uint64_t>(design_serialization::decode_property(nlohmann::json{{"type", "uint64"}, {"value", value.at("next_key")}}));

            if(next <= maximum)
            {
                throw designer_error(U"designer_key", "next > maximum");
            }

            nlohmann::json clean = design_serialization::encode_node(next_root);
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
            root.type = design_schema::get_type_name(designer_node_type_t::surface);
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

bool design_document::contains_name(const u32string &name, uint64_t except_key) const
{
    vector<const design_node_t *> pending{&state->root};

    while(!pending.empty())
    {
        const auto *node = pending.back();
        pending.pop_back();

        if((node->key != except_key) && (node->name == name))
        {
            return true;
        }

        for(const auto &child : node->child_list)
        {
            pending.push_back(&child);
        }
    }

    return false;
}

uint64_t design_document::get_parent_key(uint64_t key) const
{
    state->get_node(key);
    auto parent = implementation::find_parent(state->root, key);
    return (parent == nullptr) ? 0u : parent->key;
}

uint64_t design_document::add_control(uint64_t parent_key, const u32string &type, const u32string &name, const u32string &collection_name, const u32string &page_text)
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

        if((type == U"tabpage") && !page_text.empty())
        {
            node.property_map.insert(U"text", page_text);
        }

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

        uint64_t selected_page = implementation::get_selected_page_key(*parent);

        erase_if(parent->child_list, [key](const design_node_t &node)
        {
            return node.key == key;
        });

        implementation::restore_selected_page(*parent, selected_page);
    });
}

u32string design_document::get_rename_error(uint64_t key, const u32string &name) const
{
    if(key == state->root.key)
    {
        return U"designer_readonly_name";
    }

    if(name.empty() || (name.find(U'\0') != u32string::npos))
    {
        return U"designer_invalid_name";
    }

    auto parent = implementation::find_parent(state->root, key);

    if(parent == nullptr)
    {
        return U"designer_missing_selection";
    }

    if(contains_name(name, key))
    {
        return U"designer_duplicate_control";
    }

    return {};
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

void design_document::set_node_list(uint64_t key, vector<design_tree_node_t> value)
{
    state->mutate([&]()
    {
        auto &node = state->get_node(key);

        if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::tree)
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

        if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::toolbar)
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

        if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::table)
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

        if(design_schema::get_control_registration(node.type).content_type != designer_content_type_t::table)
        {
            throw designer_error(U"designer_type", "row_list belongs to a table");
        }

        node.row_list = move(value);
    });
}

void design_document::set_property(uint64_t key, const u32string &name, design_property_value_t value)
{
    if(name == design_schema::get_property_name(get_node(key).type, designer_property_role_t::identity))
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
        validate_design_name(name);
        nlohmann::json encoded = design_serialization::encode_property(value);
        auto &property_map = state->get_node(key).property_map;

        if(property_map.contains(name) && (design_serialization::encode_property(property_map.get_value(name)) == encoded))
        {
            return;
        }

        design_property_map next = property_map;
        next.remove(name);
        next.insert(name, move(value));
        design_node_t candidate;
        candidate.type = state->get_node(key).type;
        candidate.property_map = next;
        design_serialization::validate_property_map(candidate);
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

void design_document::set_page_text(uint64_t key, const u32string &text)
{
    set_property(key, U"text", text);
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

        uint64_t source_key = parent->key;
        uint64_t source_selection = implementation::get_selected_page_key(*parent);
        uint64_t target_selection = implementation::get_selected_page_key(state->get_node(parent_key));
        design_node_t moved = node;

        erase_if(parent->child_list, [key](const design_node_t &child)
        {
            return child.key == key;
        });

        auto &target = state->get_node(parent_key);
        moved.collection_name = target_collection;
        size_t position = min(index, target.child_list.size());
        target.child_list.insert(target.child_list.begin() + static_cast<ptrdiff_t>(position), move(moved));
        implementation::restore_selected_page(target, target_selection);

        if(source_key != parent_key)
        {
            implementation::restore_selected_page(state->get_node(source_key), source_selection);
        }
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

    implementation::validate_tree(state->root);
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
    return state->disk_missing || (design_serialization::encode_node(state->root) != state->saved_root);
}

void design_document::set_disk_missing(bool value)
{
    state->disk_missing = value;
}

const filesystem::path &design_document::get_path() const
{
    return state->path;
}

const optional<design_file_fingerprint_t> &design_document::get_disk_fingerprint() const
{
    return state->disk_fingerprint;
}

string design_document::get_json_text() const
{
    return design_serialization::format_json(state->get_description());
}

void design_document::load_json_text(const string &text)
{
    try
    {
        state->load_description(nlohmann::json::parse(text));
        state->path.clear();
        state->disk_fingerprint.reset();
        state->disk_missing = false;
    }
    catch(const designer_error &)
    {
        throw;
    }
    catch(const nlohmann::json::exception &)
    {
        throw designer_error(U"designer_format", "nlohmann::json::parse(text)");
    }
}

void design_document::save(const filesystem::path &path, const design_file_fingerprint_t *expected)
{
    state->save_document(path, false, expected);
}

void design_document::move_file(const filesystem::path &path, const design_file_fingerprint_t *expected)
{
    state->save_document(path, true, expected);
}

void design_document::load(const filesystem::path &path)
{
    auto target = design_file::get_actual_path(path);
    auto snapshot = design_file::inspect_file(target, {}, false);

    if(!snapshot || !snapshot->fingerprint.metadata.exists)
    {
        throw designer_error(U"designer_io", "design file exists");
    }

    load_snapshot(target, *snapshot);
}

void design_document::load_snapshot(const filesystem::path &path, const design_file_snapshot_t &snapshot)
{
    try
    {
        auto target = path;
        nlohmann::json description = nlohmann::json::parse(snapshot.text);
        auto name = form_designer_support::convert_wstr_to_u32str(target.stem().wstring());
        validate_design_name(name);
        description.at("root").at("name") = form_designer_support::convert_u32str_to_str(name);
        state->load_description(description);
        state->path = move(target);
        state->disk_fingerprint = snapshot.fingerprint;
        state->disk_missing = false;
    }
    catch(const designer_error &)
    {
        throw;
    }
    catch(const nlohmann::json::exception &)
    {
        throw designer_error(U"designer_format", "load_description(nlohmann::json::parse(snapshot.text))");
    }
}

void design_document::swap_document(design_document &other)
{
    state->require_no_transaction();
    other.state->require_no_transaction();
    state.swap(other.state);
}

u32string design_document::load_for_designer(const filesystem::path &path)
{
    error_code error;
    auto target = filesystem::absolute(path, error);

    if(error || !filesystem::is_regular_file(target, error))
    {
        return U"designer_io";
    }

    auto snapshot = design_file::inspect_file(target, {}, false);

    if(!snapshot || !snapshot->fingerprint.metadata.exists)
    {
        return U"designer_io";
    }

    auto description = nlohmann::json::parse(snapshot->text, nullptr, false);

    if((!description.is_object() || !description.contains("format")) || (description.at("format") != "easyvruifrm"))
    {
        return U"designer_invalid_file_data";
    }

    if((!description.contains("root") || !description.contains("next_key")) || !description.at("next_key").is_number_unsigned())
    {
        return U"designer_invalid_file_data";
    }

    vector<const nlohmann::json *> node_list{&description.at("root")};
    set<uint64_t> key_set;
    uint64_t next_key = description.at("next_key").get<uint64_t>();

    while(!node_list.empty())
    {
        const auto &node = *node_list.back();
        node_list.pop_back();

        if(!node.is_object())
        {
            return U"designer_tree";
        }

        for(const auto *field : {"type", "name", "collection_name"})
        {
            if(!node.contains(field) || !node.at(field).is_string())
            {
                return U"designer_tree";
            }
        }

        if(!node.contains("key") || !node.at("key").is_number_unsigned())
        {
            return U"designer_key";
        }

        uint64_t key = node.at("key").get<uint64_t>();

        if(((key == 0u) || (key >= next_key)) || !key_set.insert(key).second)
        {
            return U"designer_key";
        }

        if((!node.contains("property_map") || !node.at("property_map").is_object()) || (!node.contains("child_list") || !node.at("child_list").is_array()))
        {
            return U"designer_tree";
        }

        for(const auto &property : node.at("property_map"))
        {
            if(((!property.is_object() || (property.size() != 2u)) || (!property.contains("type") || !property.at("type").is_string())) || !property.contains("value"))
            {
                return U"designer_property_value";
            }

            if(property.at("type") == "reference_set")
            {
                auto reason = design_serialization::get_tracking_mode_error(property.at("value"));

                if(!reason.empty())
                {
                    return reason;
                }
            }
        }

        set<string> name_set;

        for(const auto &child : node.at("child_list"))
        {
            if((!child.is_object() || !child.contains("name")) || !child.at("name").is_string())
            {
                return U"designer_tree";
            }

            const auto &name = child.at("name").get_ref<const string &>();

            if(name.empty() || (name.find('\0') != string::npos))
            {
                return U"designer_invalid_name";
            }

            if(!name_set.insert(name).second)
            {
                return U"designer_duplicate_control";
            }

            node_list.push_back(&child);
        }
    }

    if(description.at("root").at("type") != "window")
    {
        return U"designer_root";
    }

    auto name = target.stem().u32string();

    if(name.empty() || (name.find(U'\0') != u32string::npos))
    {
        return U"designer_invalid_name";
    }

    description.at("root").at("name") = form_designer_support::convert_u32str_to_str(name);
    auto actual = design_file::get_actual_path(target);
    state->load_description(description);
    state->path = move(actual);
    state->disk_fingerprint = snapshot->fingerprint;
    state->disk_missing = false;
    return {};
}

u32string design_document::get_save_error(const filesystem::path &path)
{
    auto extension = path.extension().u32string();

    ranges::transform(extension, extension.begin(), [](char32_t character)
    {
        return ((character >= U'A') && (character <= U'Z')) ? static_cast<char32_t>(character + (U'a' - U'A')) : character;
    });

    if(extension != U".easyvruifrm")
    {
        return U"designer_extension";
    }

    auto name = path.stem().u32string();

    if(name.empty() || (name.find(U'\0') != u32string::npos))
    {
        return U"designer_invalid_name";
    }

    error_code error;
    auto target = filesystem::absolute(path, error);

    if(error || !filesystem::is_directory(target.parent_path(), error))
    {
        return U"designer_save_directory_missing";
    }

    if(filesystem::is_directory(target, error))
    {
        return U"designer_io";
    }

    return {};
}