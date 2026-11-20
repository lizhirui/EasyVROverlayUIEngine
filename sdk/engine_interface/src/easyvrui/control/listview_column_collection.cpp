#include "listview_column_collection.h"
#include "common/require.h"
#include "listview_column.h"
#include "listview.h"
#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <ranges>
#include <unordered_set>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    listview_column_collection::listview_column_collection(listview &owner) : owner(owner)
    {
    }

    void listview_column_collection::validate_width(const listview_column &item, uint64_t value) const
    {
        uint64_t total = value;
        uint64_t maximum = static_cast<uint64_t>(numeric_limits<int64_t>::max());
        REQUIRE((total > 0u) && (total <= maximum), error_key_t::positive_rect_required);

        for(const auto &column : item_list)
        {
            if(column.get() != &item)
            {
                REQUIRE(column->get_width() <= (maximum - total), error_key_t::positive_rect_required);
                total += column->get_width();
            }
        }
    }

    listview_column_collection::~listview_column_collection()
    {
        for(auto &item : item_list)
        {
            item->owner = nullptr;
        }
    }

    size_t listview_column_collection::get_size() const
    {
        return item_list.size();
    }

    bool listview_column_collection::contains(const listview_column &item) const
    {
        return item.owner == this;
    }

    size_t listview_column_collection::get_index(const listview_column &item) const
    {
        REQUIRE(contains(item), error_key_t::item_not_in_collection);
        return static_cast<size_t>(ranges::find(item_list, &item, &shared_ptr<listview_column>::get) - item_list.begin());
    }

    const shared_ptr<listview_column> &listview_column_collection::operator[](size_t index) const
    {
        return item_list.at(index);
    }

    void listview_column_collection::add(shared_ptr<listview_column> item)
    {
        insert(item_list.size(), move(item));
    }

    void listview_column_collection::insert(size_t index, shared_ptr<listview_column> item)
    {
        REQUIRE(item != nullptr, error_key_t::item_not_in_collection);
        REQUIRE(item->owner == nullptr, error_key_t::duplicate_control_name);
        validate_width(*item, item->get_width());
        index = min(index, item_list.size());
        item_list.insert(item_list.begin() + static_cast<ptrdiff_t>(index), item);
        item->owner = this;
        owner.notify_column_list_changed(true, item, index);
    }

    shared_ptr<listview_column> listview_column_collection::remove(size_t index)
    {
        auto removed = item_list.at(index);
        item_list.erase(item_list.begin() + static_cast<ptrdiff_t>(index));
        removed->owner = nullptr;
        owner.notify_column_list_changed(true, removed, index);
        return removed;
    }

    shared_ptr<listview_column> listview_column_collection::remove(listview_column &item)
    {
        return remove(get_index(item));
    }

    void listview_column_collection::assign(vector<shared_ptr<listview_column>> value)
    {
        if(value == item_list)
        {
            return;
        }

        unordered_set<const listview_column *> seen;
        seen.reserve(value.size());
        uint64_t total = 0u;
        const uint64_t MAXIMUM = static_cast<uint64_t>(numeric_limits<int64_t>::max());

        for(const auto &item : value)
        {
            REQUIRE(item != nullptr, error_key_t::item_not_in_collection);
            REQUIRE((item->owner == nullptr) || (item->owner == this), error_key_t::duplicate_control_name);
            REQUIRE(seen.insert(item.get()).second, error_key_t::duplicate_control_name);
            REQUIRE(item->get_width() <= (MAXIMUM - total), error_key_t::positive_rect_required);
            total += item->get_width();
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
        owner.notify_column_list_changed();
    }

    void listview_column_collection::clear()
    {
        assign({});
    }
}