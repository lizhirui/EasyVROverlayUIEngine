#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <memory>
#include <vector>

namespace easyvrui
{
    class tree_node;
    class treeview;

    class tree_node_collection
    {
        private:
            friend class treeview;
            friend class tree_node;
            tree_node *parent = nullptr;
            treeview *tree = nullptr;
            std::vector<std::shared_ptr<tree_node>> item_list;

            explicit tree_node_collection(tree_node &parent);
            explicit tree_node_collection(treeview &tree);
            tree_node_collection(const tree_node_collection &) = delete;
            tree_node_collection &operator=(const tree_node_collection &) = delete;
            treeview *get_tree() const;
            void validate_node(const std::shared_ptr<tree_node> &item) const;

        public:
            ENGINE_INTERFACE_API ~tree_node_collection();
            ENGINE_INTERFACE_API size_t get_size() const;
            ENGINE_INTERFACE_API bool contains(const tree_node &item) const;
            ENGINE_INTERFACE_API size_t get_index(const tree_node &item) const;
            ENGINE_INTERFACE_API const std::shared_ptr<tree_node> &operator[](size_t index) const;
            ENGINE_INTERFACE_API void add(std::shared_ptr<tree_node> item);
            ENGINE_INTERFACE_API void insert(size_t index, std::shared_ptr<tree_node> item);
            ENGINE_INTERFACE_API std::shared_ptr<tree_node> remove(size_t index);
            ENGINE_INTERFACE_API std::shared_ptr<tree_node> remove(tree_node &item);
            ENGINE_INTERFACE_API void assign(std::vector<std::shared_ptr<tree_node>> value);
            ENGINE_INTERFACE_API void clear();
    };
}