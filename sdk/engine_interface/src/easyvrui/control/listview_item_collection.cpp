#include "listview_item_collection.h"
#include "common/require.h"
#include "listview_item.h"
#include "listview.h"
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

    listview_item_collection::listview_item_collection(listview &owner) : owner(owner)
    {
    }

    listview_item_collection::~listview_item_collection()
    {
        for(auto &item : item_list)
        {
            item->owner = nullptr;
        }
    }

    size_t listview_item_collection::get_size() const
    {
        return item_list.size();
    }

    bool listview_item_collection::contains(const listview_item &item) const
    {
        return item.owner == this;
    }

    size_t listview_item_collection::get_index(const listview_item &item) const
    {
        REQUIRE(contains(item), error_key_t::item_not_in_collection);
        return static_cast<size_t>(ranges::find(item_list, &item, &shared_ptr<listview_item>::get) - item_list.begin());
    }

    const shared_ptr<listview_item> &listview_item_collection::operator[](size_t index) const
    {
        return item_list.at(index);
    }

    void listview_item_collection::add(shared_ptr<listview_item> item)
    {
        insert(item_list.size(), move(item));
    }

    void listview_item_collection::insert(size_t index, shared_ptr<listview_item> item)
    {
        REQUIRE(item != nullptr, error_key_t::item_not_in_collection);
        REQUIRE(item->owner == nullptr, error_key_t::duplicate_control_name);
        index = min(index, item_list.size());
        item_list.insert(item_list.begin() + static_cast<ptrdiff_t>(index), item);
        item->owner = this;
        owner.notify_item_list_changed(item, index);
    }

    shared_ptr<listview_item> listview_item_collection::remove(size_t index)
    {
        auto removed = item_list.at(index);
        item_list.erase(item_list.begin() + static_cast<ptrdiff_t>(index));
        removed->owner = nullptr;
        owner.notify_item_list_changed(removed, index);
        return removed;
    }

    shared_ptr<listview_item> listview_item_collection::remove(listview_item &item)
    {
        return remove(get_index(item));
    }

    void listview_item_collection::assign(vector<shared_ptr<listview_item>> value)
    {
        if(value == item_list)
        {
            return;
        }

        unordered_set<const listview_item *> seen;
        seen.reserve(value.size());

        for(const auto &item : value)
        {
            REQUIRE(item != nullptr, error_key_t::item_not_in_collection);
            REQUIRE((item->owner == nullptr) || (item->owner == this), error_key_t::duplicate_control_name);
            REQUIRE(seen.insert(item.get()).second, error_key_t::duplicate_control_name);
        }

        for(auto &item : item_list)
        {
            item->owner = nullptr;
        }

        for(auto &item : value)
        {
            item->owner = this;
        }

        value.swap(item_list);
        owner.notify_item_list_changed();
    }

    void listview_item_collection::clear()
    {
        assign({});
    }
}