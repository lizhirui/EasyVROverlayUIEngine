#pragma once

#include "easyvr/control/property.h"
#include "easyvr/control/treeview.h"
#include "easyvr/control/grid.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct design_toolbar_button_t
{
    std::u32string name;
    std::u32string icon;
    bool separator = false;
    bool enabled = true;
    std::u32string tooltip_text;

    bool operator==(const design_toolbar_button_t &) const = default;
};

struct design_node_t
{
    uint64_t key = 0u;
    std::u32string type;
    std::u32string name;
    easyvr::property_container property_map;
    std::vector<design_node_t> child_list;
    std::vector<easyvr::tree_node_t> node_list;
    std::vector<design_toolbar_button_t> button_list;
    std::vector<easyvr::grid_column_t> column_list;
    std::vector<std::vector<easyvr::grid_value_t>> row_list;
    std::u32string collection_name = U"control_list";
    std::u32string collection_text;
    std::map<std::u32string, std::u32string> event_handler_map;
};

class design_document
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        explicit design_document(const std::u32string &name = U"form_window");
        ~design_document();
        design_document(const design_document &) = delete;
        design_document &operator=(const design_document &) = delete;
        const design_node_t &get_root() const;
        const design_node_t &get_node(uint64_t key) const;
        bool contains_node(uint64_t key) const;
        uint64_t get_parent_key(uint64_t key) const;
        uint64_t add_control(uint64_t parent_key, const std::u32string &type, const std::u32string &name, const std::u32string &collection_name = U"control_list", const std::u32string &collection_text = {});
        void remove_node(uint64_t key);
        void rename_node(uint64_t key, const std::u32string &name);
        void set_property(uint64_t key, const std::u32string &name, easyvr::property_value value);
        void remove_property(uint64_t key, const std::u32string &name);
        void set_node_list(uint64_t key, std::vector<easyvr::tree_node_t> value);
        void set_button_list(uint64_t key, std::vector<design_toolbar_button_t> value);
        void set_column_list(uint64_t key, std::vector<easyvr::grid_column_t> value);
        void set_row_list(uint64_t key, std::vector<std::vector<easyvr::grid_value_t>> value);
        void set_collection_text(uint64_t key, const std::u32string &text);
        void set_event_handler(uint64_t key, const std::u32string &event_name, const std::u32string &handler_name);
        void remove_event_handler(uint64_t key, const std::u32string &event_name);
        void move_node(uint64_t key, uint64_t parent_key, const std::u32string &collection_name, size_t index);
        void begin_transaction();
        bool commit_transaction();
        void rollback_transaction();
        bool get_transaction_active() const;
        bool get_can_undo() const;
        bool get_can_redo() const;
        bool undo();
        bool redo();
        bool get_dirty() const;
        const std::filesystem::path &get_path() const;
        std::string get_json_text() const;
        void load_json_text(const std::string &text);
        void save(const std::filesystem::path &path);
        void move_file(const std::filesystem::path &path);
        void load(const std::filesystem::path &path);
};