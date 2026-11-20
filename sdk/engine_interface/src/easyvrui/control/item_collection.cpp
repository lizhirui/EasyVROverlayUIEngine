#include "item_collection.h"
#include "easyvrui/common/require.h"
#include "internal/control_access.h"
#include "item_control.h"
#include "common/value.h"
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    item_collection::item_collection(item_control &owner) : owner(&owner)
    {
    }

    void item_collection::notify_changed(const vector<u32string> &previous)
    {
        owner->handle_item_list_changed(previous);
    }

    void item_collection::add(const u32string &item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto previous = value_list;
        value_list.push_back(item);
        notify_changed(previous);
    }

    void item_collection::insert(size_t index, const u32string &item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto previous = value_list;
        index = min(index, value_list.size());
        value_list.insert(value_list.begin() + static_cast<ptrdiff_t>(index), item);
        notify_changed(previous);
    }

    u32string item_collection::remove(size_t index)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto previous = value_list;
        REQUIRE(index < value_list.size(), error_key_t::item_index_out_of_range);
        u32string result = value_list.at(index);
        value_list.erase(value_list.begin() + static_cast<ptrdiff_t>(index));
        notify_changed(previous);
        return result;
    }

    u32string item_collection::remove(const u32string &item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto previous = value_list;
        auto found = ranges::find(value_list, item);
        REQUIRE(found != value_list.end(), error_key_t::item_not_in_collection);
        u32string result = *found;
        value_list.erase(found);
        notify_changed(previous);
        return result;
    }

    void item_collection::clear()
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto previous = value_list;

        if(value_list.empty())
        {
            return;
        }

        value_list.clear();
        notify_changed(previous);
    }

    void item_collection::assign(const vector<u32string> &item_list)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);

        if(value_list == item_list)
        {
            return;
        }

        auto previous = value_list;
        value_list = item_list;
        notify_changed(previous);
    }

    size_t item_collection::get_size() const
    {
        return value_list.size();
    }

    bool item_collection::is_empty() const
    {
        return value_list.empty();
    }

    bool item_collection::contains(const u32string &item) const
    {
        return ranges::find(value_list, item) != value_list.end();
    }

    const u32string &item_collection::get_item(size_t index) const
    {
        return value_list.at(index);
    }

    const u32string &item_collection::operator[](size_t index) const
    {
        return get_item(index);
    }

    size_t item_collection::get_index(const u32string &item) const
    {
        auto found = ranges::find(value_list, item);
        REQUIRE(found != value_list.end(), error_key_t::item_not_in_collection);
        return static_cast<size_t>(distance(value_list.begin(), found));
    }

    const vector<u32string> &item_collection::get_item_list() const
    {
        return value_list;
    }
}