#include "tree_node.h"
#include "treeview.h"
#include <string>
#include <utility>

namespace easyvrui
{
    using namespace std;

    tree_node *tree_node::get_parent() const
    {
        return owner ? owner->parent : nullptr;
    }

    treeview *tree_node::get_tree() const
    {
        return owner ? owner->get_tree() : nullptr;
    }

    tree_node::tree_node(u32string text, bool expanded, u32string tag) : node_list(*this), text(move(text)), tag(move(tag)), expanded(expanded)
    {
    }

    tree_node::~tree_node() = default;

    const u32string &tree_node::get_text() const
    {
        return text;
    }

    void tree_node::set_text(const u32string &value)
    {
        if(text != value)
        {
            text = value;

            if(auto tree = get_tree())
            {
                tree->invalidate();
            }
        }
    }

    const u32string &tree_node::get_tag() const
    {
        return tag;
    }

    void tree_node::set_tag(const u32string &value)
    {
        tag = value;
    }

    bool tree_node::get_expanded() const
    {
        return expanded;
    }

    void tree_node::set_expanded(bool value)
    {
        if(expanded == value)
        {
            return;
        }

        expanded = value;

        if(auto tree = get_tree())
        {
            tree->notify_node_expanded(*this);
        }
    }

    void tree_node::expand()
    {
        set_expanded(true);
    }

    void tree_node::collapse()
    {
        set_expanded(false);
    }

    tree_node_collection &tree_node::get_node_list()
    {
        return node_list;
    }

    const tree_node_collection &tree_node::get_node_list() const
    {
        return node_list;
    }
}