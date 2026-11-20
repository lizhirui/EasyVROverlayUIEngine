#include "listview_cell_collection.h"
#include "common/require.h"
#include "listview_item.h"
#include <algorithm>
#include <cstddef>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    listview_cell_collection::listview_cell_collection(listview_item &owner, vector<u32string> value) : owner(owner), cell_list(move(value))
    {
    }

    size_t listview_cell_collection::get_size() const
    {
        return cell_list.size();
    }

    bool listview_cell_collection::contains(const u32string &item) const
    {
        return ranges::find(cell_list, item) != cell_list.end();
    }

    size_t listview_cell_collection::get_index(const u32string &item) const
    {
        auto found = ranges::find(cell_list, item);
        REQUIRE(found != cell_list.end(), error_key_t::item_not_in_collection);
        return static_cast<size_t>(found - cell_list.begin());
    }

    const u32string &listview_cell_collection::operator[](size_t index) const
    {
        return cell_list.at(index);
    }

    void listview_cell_collection::set_cell(size_t index, const u32string &value)
    {
        auto &item = cell_list.at(index);

        if(item != value)
        {
            item = value;
            owner.notify_changed();
        }
    }

    void listview_cell_collection::add(u32string item)
    {
        insert(cell_list.size(), move(item));
    }

    void listview_cell_collection::insert(size_t index, u32string item)
    {
        cell_list.insert(cell_list.begin() + static_cast<ptrdiff_t>(min(index, cell_list.size())), move(item));
        owner.notify_changed();
    }

    u32string listview_cell_collection::remove(size_t index)
    {
        auto removed = move(cell_list.at(index));
        cell_list.erase(cell_list.begin() + static_cast<ptrdiff_t>(index));
        owner.notify_changed();
        return removed;
    }

    u32string listview_cell_collection::remove(const u32string &item)
    {
        return remove(get_index(item));
    }

    void listview_cell_collection::assign(vector<u32string> value)
    {
        if(value != cell_list)
        {
            cell_list = move(value);
            owner.notify_changed();
        }
    }

    void listview_cell_collection::clear()
    {
        assign({});
    }
}