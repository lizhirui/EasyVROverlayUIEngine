#pragma once

#include <easyvrui.h>
#include "../design_property_map.h"
#include "../driver/design_file.h"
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

struct design_tree_node_t
{
    std::u32string tag;
    std::u32string text;
    std::vector<design_tree_node_t> child_list;
    bool expanded = false;
};

struct design_node_t
{
    uint64_t key = 0u;
    std::u32string type;
    std::u32string name;
    design_property_map property_map;
    std::vector<design_node_t> child_list;
    std::vector<design_tree_node_t> node_list;
    std::vector<design_toolbar_button_t> button_list;
    std::vector<easyvrui::grid_column_t> column_list;
    std::vector<std::vector<easyvrui::grid_value_t>> row_list;
    std::u32string collection_name = U"control_list";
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
        bool contains_name(const std::u32string &name, uint64_t except_key = 0u) const;
        uint64_t get_parent_key(uint64_t key) const;
        std::u32string get_rename_error(uint64_t key, const std::u32string &name) const;
        uint64_t add_control(uint64_t parent_key, const std::u32string &type, const std::u32string &name, const std::u32string &collection_name = U"control_list", const std::u32string &page_text = {});
        void remove_node(uint64_t key);
        void rename_node(uint64_t key, const std::u32string &name);
        void set_property(uint64_t key, const std::u32string &name, design_property_value_t value);
        void remove_property(uint64_t key, const std::u32string &name);
        void set_node_list(uint64_t key, std::vector<design_tree_node_t> value);
        void set_button_list(uint64_t key, std::vector<design_toolbar_button_t> value);
        void set_column_list(uint64_t key, std::vector<easyvrui::grid_column_t> value);
        void set_row_list(uint64_t key, std::vector<std::vector<easyvrui::grid_value_t>> value);
        void set_page_text(uint64_t key, const std::u32string &text);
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
        void set_disk_missing(bool value);
        const std::filesystem::path &get_path() const;
        const std::optional<design_file_fingerprint_t> &get_disk_fingerprint() const;
        std::string get_json_text() const;
        void load_json_text(const std::string &text);
        void save(const std::filesystem::path &path, const design_file_fingerprint_t *expected = nullptr);
        void move_file(const std::filesystem::path &path, const design_file_fingerprint_t *expected = nullptr);
        void load(const std::filesystem::path &path);
        void load_snapshot(const std::filesystem::path &path, const design_file_snapshot_t &snapshot);
        void swap_document(design_document &other);
        std::u32string load_for_designer(const std::filesystem::path &path);
        static std::u32string get_save_error(const std::filesystem::path &path);
};