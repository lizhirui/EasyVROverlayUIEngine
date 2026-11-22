#include "tree_node_collection.h"
#include "common/require.h"
#include "tree_node.h"
#include "treeview.h"
#include <algorithm>
#include <cstddef>
#include <memory>
#include <ranges>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    tree_node_collection::tree_node_collection(tree_node &parent) : parent(&parent)
    {
    }

    tree_node_collection::tree_node_collection(treeview &tree) : tree(&tree)
    {
    }

    treeview *tree_node_collection::get_tree() const
    {
        auto collection = this;

        while(collection && collection->parent)
        {
            collection = collection->parent->owner;
        }

        return collection ? collection->tree : nullptr;
    }

    void tree_node_collection::validate_node(const shared_ptr<tree_node> &item) const
    {
        REQUIRE(item != nullptr, error_key_t::item_not_in_collection);
        REQUIRE((item->owner == nullptr) || (item->owner == this), error_key_t::duplicate_control_name);

        for(auto ancestor = parent;ancestor;ancestor = ancestor->get_parent())
        {
            REQUIRE(ancestor != item.get(), error_key_t::duplicate_control_name);
        }
    }

    tree_node_collection::~tree_node_collection()
    {
        for(auto &item : item_list)
        {
            item->owner = nullptr;
        }
    }

    size_t tree_node_collection::get_size() const
    {
        return item_list.size();
    }

    bool tree_node_collection::contains(const tree_node &item) const
    {
        return item.owner == this;
    }

    size_t tree_node_collection::get_index(const tree_node &item) const
    {
        REQUIRE(contains(item), error_key_t::item_not_in_collection);
        return static_cast<size_t>(ranges::find(item_list, &item, &shared_ptr<tree_node>::get) - item_list.begin());
    }

    const shared_ptr<tree_node> &tree_node_collection::operator[](size_t index) const
    {
        return item_list.at(index);
    }

    void tree_node_collection::add(shared_ptr<tree_node> item)
    {
        insert(item_list.size(), move(item));
    }

    void tree_node_collection::insert(size_t index, shared_ptr<tree_node> item)
    {
        validate_node(item);
        REQUIRE(item->owner == nullptr, error_key_t::duplicate_control_name);
        item_list.insert(item_list.begin() + static_cast<ptrdiff_t>(min(index, item_list.size())), item);
        item->owner = this;

        if(auto attached_tree = get_tree())
        {
            attached_tree->notify_node_list_changed();
        }
    }

    shared_ptr<tree_node> tree_node_collection::remove(size_t index)
    {
        auto removed = item_list.at(index);
        item_list.erase(item_list.begin() + static_cast<ptrdiff_t>(index));
        removed->owner = nullptr;

        if(auto attached_tree = get_tree())
        {
            attached_tree->notify_node_list_changed();
        }

        return removed;
    }

    shared_ptr<tree_node> tree_node_collection::remove(tree_node &item)
    {
        return remove(get_index(item));
    }

    void tree_node_collection::assign(vector<shared_ptr<tree_node>> value)
    {
        unordered_set<const tree_node *> seen;
        seen.reserve(value.size());

        for(auto &item : value)
        {
            validate_node(item);
            REQUIRE(seen.insert(item.get()).second, error_key_t::duplicate_control_name);
        }

        if(value == item_list)
        {
            return;
        }

        for(auto &item : item_list)
        {
            item->owner = nullptr;
        }

        for(auto &item : value)
        {
            item->owner = this;
        }

        item_list.swap(value);

        if(auto attached_tree = get_tree())
        {
            attached_tree->notify_node_list_changed();
        }
    }

    void tree_node_collection::clear()
    {
        assign({});
    }
}