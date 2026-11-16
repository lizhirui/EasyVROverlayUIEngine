#include "control_collection.h"
#include "common/error.h"
#include "internal/control_access.h"
#include "container_control.h"
#include "radiobutton.h"
#include "common/text_encoding.h"
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <cstdint>
#include <exception>

namespace easyvrui
{
    using namespace std;

    control_collection::control_collection(container_control &owner) : owner(&owner)
    {
    }

    container_control &control_collection::get_owner() const
    {
        return *owner;
    }

    size_t control_collection::get_size() const
    {
        return entry_list.size();
    }

    bool control_collection::is_empty() const
    {
        return entry_list.empty();
    }

    bool control_collection::contains(const control &item) const
    {
        auto found = name_map.find(item.get_name());
        return (found != name_map.end()) && (found->second == &item);
    }

    bool control_collection::contains(const u32string &name) const
    {
        return name_map.contains(name);
    }

    control &control_collection::get_control(size_t index) const
    {
        return *entry_list.at(index);
    }

    control &control_collection::get_control(const u32string &name) const
    {
        return *name_map.at(name);
    }

    size_t control_collection::get_index(const control &item) const
    {
        auto found = ranges::find(entry_list, &item);

        if(found == entry_list.end())
        {
            fail(error_key_t::control_not_in_container);
        }

        return static_cast<size_t>(distance(entry_list.begin(), found));
    }

    const vector<control *> &control_collection::get_item_list() const
    {
        return entry_list;
    }

    void control_collection::notify_control_added(control &item, size_t index)
    {
        owner->notify_control_added(item, index);
    }

    void control_collection::notify_control_removed(control &item, size_t index, bool)
    {
        owner->notify_control_removed(item, index);
    }

    void control_collection::release_control_list() noexcept
    {
        auto removed_item_list = move(entry_list);
        auto retained_item_map = move(ownership);
        entry_list.clear();
        name_map.clear();
        ownership.clear();

        for(auto item : removed_item_list)
        {
            try
            {
                if(!contains(*item) && (item->get_parent() == owner))
                {
                    item->detach_parent();
                }
            }
            catch(...)
            {
            }

            auto retained = retained_item_map.find(item);

            if((retained != retained_item_map.end()) && contains(*item))
            {
                try
                {
                    ownership.try_emplace(item, retained->second);
                }
                catch(...)
                {
                }
            }
        }
    }

    control_collection::~control_collection()
    {
        release_control_list();
    }

    void control_collection::insert(size_t index, control &item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto retained_item = control_access::get_retained_owner(item);

        if(name_map.contains(item.get_name()))
        {
            fail(error_key_t::duplicate_control_name, convert_u32str_to_str(item.get_name()));
        }

        owner->validate_control(item);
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
                try
                {
                    item.detach_parent();
                }
                catch(...)
                {
                }
            }

            throw;
        }

        if(auto selected = dynamic_cast<radiobutton *>(&item); (selected != nullptr) && selected->get_checked())
        {
            selected->set_checked(true);
        }

        owner->invalidate();
        notify_control_added(item, index);
    }

    void control_collection::insert(size_t index, std::shared_ptr<control> item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        REQUIRE(item != nullptr, error_key_t::control_required);
        auto pointer = item.get();
        ownership.emplace(pointer, item);

        try
        {
            control_collection::insert(index, *pointer);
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

    void control_collection::add(control &item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        insert(entry_list.size(), item);
    }

    void control_collection::add(std::shared_ptr<control> item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        insert(entry_list.size(), std::move(item));
    }

    shared_ptr<control> control_collection::remove(size_t index)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        control &item = get_control(index);
        auto retained = ownership.contains(&item) ? ownership.at(&item) : shared_ptr<control>{};
        exception_ptr error;

        if(static_cast<int64_t>(retained.use_count()) == int64_t{0})
        {
            retained = dynamic_pointer_cast<control>(item.weak_from_this().lock());
        }

        if(!retained)
        {
            retained = shared_ptr<control>(shared_ptr<control>{}, &item);
        }

        entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
        name_map.erase(item.get_name());
        ownership.erase(&item);

        try
        {
            item.detach_parent();
        }
        catch(...)
        {
            error = current_exception();
        }

        try
        {
            notify_control_removed(item, index, false);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(contains(item) && (static_cast<int64_t>(retained.use_count()) > int64_t{0}))
        {
            try
            {
                ownership.try_emplace(&item, retained);
            }
            catch(...)
            {
                if(!error)
                {
                    error = current_exception();
                }
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }

        return retained;
    }

    shared_ptr<control> control_collection::remove(control &item)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        size_t index = get_index(item);
        return remove(index);
    }

    shared_ptr<control> control_collection::remove(const u32string &name)
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        return remove(get_control(name));
    }

    void control_collection::clear()
    {
        auto retained_owner = control_access::get_retained_owner(*owner);
        auto removed_item_list = std::move(entry_list);
        auto retained_item_map = std::move(ownership);
        exception_ptr error;
        entry_list.clear();
        name_map.clear();
        ownership.clear();

        try
        {
            owner->notify_control_list_cleared();
        }
        catch(...)
        {
            error = current_exception();
        }

        for(size_t index = removed_item_list.size();index > 0u;index--)
        {
            auto item = removed_item_list[index - size_t{1u}];
            auto retained = retained_item_map.find(item);

            try
            {
                if(!contains(*item) && (item->get_parent() == owner))
                {
                    item->detach_parent();
                }
            }
            catch(...)
            {
                if(!error)
                {
                    error = current_exception();
                }
            }

            try
            {
                notify_control_removed(*item, index - size_t{1u}, true);
            }
            catch(...)
            {
                if(!error)
                {
                    error = current_exception();
                }
            }

            if((retained != retained_item_map.end()) && contains(*item))
            {
                try
                {
                    ownership.try_emplace(item, retained->second);
                }
                catch(...)
                {
                    if(!error)
                    {
                        error = current_exception();
                    }
                }
            }
        }

        retained_item_map.clear();

        if(error)
        {
            rethrow_exception(error);
        }
    }

    control &control_collection::operator[](size_t index) const
    {
        return get_control(index);
    }

    control &control_collection::operator[](const u32string &name) const
    {
        return get_control(name);
    }
}