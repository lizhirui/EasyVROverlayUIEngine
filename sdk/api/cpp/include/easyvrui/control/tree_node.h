#pragma once

#include "engine_interface_api.h"
#include "tree_node_collection.h"
#include <memory>
#include <string>

namespace easyvrui
{
    class tree_node : public std::enable_shared_from_this<tree_node>
    {
        private:
            friend class tree_node_collection;
            friend class treeview;
            tree_node_collection node_list;
            tree_node_collection *owner = nullptr;
            std::u32string text;
            std::u32string tag;
            bool expanded = false;

            treeview *get_tree() const;
            tree_node(const tree_node &) = delete;
            tree_node &operator=(const tree_node &) = delete;

        public:
            ENGINE_INTERFACE_API explicit tree_node(std::u32string text = {}, bool expanded = false, std::u32string tag = {});
            ENGINE_INTERFACE_API ~tree_node();
            ENGINE_INTERFACE_API const std::u32string &get_text() const;
            ENGINE_INTERFACE_API void set_text(const std::u32string &value);
            ENGINE_INTERFACE_API const std::u32string &get_tag() const;
            ENGINE_INTERFACE_API void set_tag(const std::u32string &value);
            ENGINE_INTERFACE_API bool get_expanded() const;
            ENGINE_INTERFACE_API void set_expanded(bool value);
            ENGINE_INTERFACE_API void expand();
            ENGINE_INTERFACE_API void collapse();
            ENGINE_INTERFACE_API tree_node *get_parent() const;
            ENGINE_INTERFACE_API tree_node_collection &get_node_list();
            ENGINE_INTERFACE_API const tree_node_collection &get_node_list() const;
    };
}