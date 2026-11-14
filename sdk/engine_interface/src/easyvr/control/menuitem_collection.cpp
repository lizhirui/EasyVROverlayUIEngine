#include "menuitem_collection.h"
#include "menu_container.h"
#include "menuitem.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include <algorithm>
#include <exception>
#include <iterator>
#include <utility>

namespace easyvr
{
    using namespace std;

    menuitem_collection::menuitem_collection(menu_container &owner) : owner(&owner)
    {
    }

    menuitem_collection::~menuitem_collection()
    {
        auto removed = move(entry_list);
        name_map.clear();

        for(auto item : removed)
        {
            try
            {
                if(item->get_parent() == owner)
                {
                    item->detach_parent();
                }
            }
            catch(...)
            {
            }
        }
    }

    size_t menuitem_collection::get_size() const
    {
        return entry_list.size();
    }

    bool menuitem_collection::is_empty() const
    {
        return entry_list.empty();
    }

    bool menuitem_collection::contains(const menuitem &item) const
    {
        auto found = name_map.find(item.get_name());
        return (found != name_map.end()) && (found->second == &item);
    }

    bool menuitem_collection::contains(const u32string &name) const
    {
        return name_map.contains(name);
    }

    menuitem &menuitem_collection::get_item(size_t index) const
    {
        return *entry_list.at(index);
    }

    menuitem &menuitem_collection::get_item(const u32string &name) const
    {
        return *name_map.at(name);
    }

    size_t menuitem_collection::get_index(const menuitem &item) const
    {
        auto found = ranges::find(entry_list, &item);
        REQUIRE(found != entry_list.end(), error_key_t::item_not_in_collection);
        return static_cast<size_t>(distance(entry_list.begin(), found));
    }

    const vector<menuitem *> &menuitem_collection::get_item_list() const
    {
        return entry_list;
    }

    void menuitem_collection::insert(size_t index, menuitem &item)
    {
        auto retained_owner = owner->weak_from_this().lock();
        auto change = owner->get_change_guard();
        REQUIRE(!name_map.contains(item.get_name()), error_key_t::duplicate_control_name, convert_u32str_to_str(item.get_name()));
        REQUIRE(item.get_parent() == nullptr, error_key_t::control_has_parent);
        index = min(index, entry_list.size());
        name_map.emplace(item.get_name(), &item);

        try
        {
            entry_list.insert(entry_list.begin() + static_cast<ptrdiff_t>(index), &item);
        }
        catch(...)
        {
            name_map.erase(item.get_name());
            throw;
        }

        try
        {
            item.attach_parent(*owner);
        }
        catch(...)
        {
            entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
            name_map.erase(item.get_name());

            if(item.get_parent() == owner)
            {
                item.detach_parent();
            }

            throw;
        }

        owner->notify_menu_changed();
        event_data_t event{*owner, {}, U"item_added"};
        event.data.insert(U"menuitem", item.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        owner->on_item_added.call(*owner, event);
    }

    void menuitem_collection::insert(size_t index, shared_ptr<menuitem> item)
    {
        auto retained_owner = owner->weak_from_this().lock();
        REQUIRE(item != nullptr, error_key_t::control_required);
        auto pointer = item.get();
        ownership.try_emplace(pointer, item);

        try
        {
            insert(index, *pointer);
        }
        catch(...)
        {
            if(!contains(*pointer))
            {
                ownership.erase(pointer);
            }

            throw;
        }
    }

    void menuitem_collection::add(menuitem &item)
    {
        insert(entry_list.size(), item);
    }

    void menuitem_collection::add(shared_ptr<menuitem> item)
    {
        insert(entry_list.size(), move(item));
    }

    shared_ptr<menuitem> menuitem_collection::remove(size_t index)
    {
        auto retained_owner = owner->weak_from_this().lock();
        auto change = owner->get_change_guard();
        auto &item = get_item(index);
        auto retained = ownership.contains(&item) ? ownership.at(&item) : dynamic_pointer_cast<menuitem>(item.weak_from_this().lock());

        if(!retained)
        {
            retained = shared_ptr<menuitem>(shared_ptr<menuitem>{}, &item);
        }

        entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
        name_map.erase(item.get_name());
        ownership.erase(&item);
        exception_ptr failure;

        try
        {
            item.detach_parent();
        }
        catch(...)
        {
            failure = current_exception();
        }

        try
        {
            owner->notify_menu_changed();
            event_data_t event{*owner, {}, U"item_removed"};
            event.data.insert(U"menuitem", item.get_id());
            event.data.insert(U"index", static_cast<uint64_t>(index));
            owner->on_item_removed.call(*owner, event);
        }
        catch(...)
        {
            if(!failure)
            {
                failure = current_exception();
            }
        }

        if(contains(item) && retained.use_count())
        {
            ownership.try_emplace(&item, retained);
        }

        if(failure)
        {
            rethrow_exception(failure);
        }

        return retained;
    }

    shared_ptr<menuitem> menuitem_collection::remove(menuitem &item)
    {
        return remove(get_index(item));
    }

    shared_ptr<menuitem> menuitem_collection::remove(const u32string &name)
    {
        return remove(get_item(name));
    }

    void menuitem_collection::clear()
    {
        auto retained_owner = owner->weak_from_this().lock();
        auto change = owner->get_change_guard();
        auto removed = move(entry_list);
        auto retained = move(ownership);
        entry_list.clear();
        name_map.clear();
        ownership.clear();
        exception_ptr failure;

        for(size_t index = 0u;index < removed.size();index++)
        {
            auto item = removed[index];

            try
            {
                if(item->get_parent() == owner)
                {
                    item->detach_parent();
                }

                event_data_t event{*owner, {}, U"item_removed"};
                event.data.insert(U"menuitem", item->get_id());
                event.data.insert(U"index", static_cast<uint64_t>(index));
                owner->on_item_removed.call(*owner, event);
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }

            if(contains(*item) && retained.contains(item))
            {
                ownership.try_emplace(item, retained.at(item));
            }
        }

        owner->notify_menu_changed();

        if(failure)
        {
            rethrow_exception(failure);
        }
    }

    menuitem &menuitem_collection::operator[](size_t index) const
    {
        return get_item(index);
    }

    menuitem &menuitem_collection::operator[](const u32string &name) const
    {
        return get_item(name);
    }
}