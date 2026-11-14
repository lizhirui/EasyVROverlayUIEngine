#include "control_collection.h"
#include "container_control.h"
#include "radiobutton.h"
#include "core/ui_runtime.h"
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

namespace easyvr
{
    using namespace std;

    void control_collection::insert(size_t index, control &item)
    {
        auto change = owner->get_change_guard();

        if(name_map.contains(item.get_name()))
        {
            fail(error_key_t::duplicate_control_name, convert_u32str_to_str(item.get_name()));
        }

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
        event_data_t event{*owner, {}};
        event.data.insert(U"control", item.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        owner->on_control_added.call(*owner, event);
    }

    void control_collection::add(control &item)
    {
        insert(entry_list.size(), item);
    }

    void control_collection::clear()
    {
        auto change = owner->get_change_guard();
        auto removed_item_list = std::move(entry_list);
        auto retained_item_map = std::move(ownership);
        exception_ptr error;
        entry_list.clear();
        name_map.clear();
        ownership.clear();

        for(size_t index = removed_item_list.size();index > 0u;index--)
        {
            auto item = removed_item_list[index - size_t{1u}];
            auto retained = retained_item_map.find(item);

            try
            {
                item->detach_parent();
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
                event_data_t event{*owner, {}};
                event.data.insert(U"control", item->get_id());
                event.data.insert(U"index", static_cast<uint64_t>(index - size_t{1u}));
                owner->on_control_removed.call(*owner, event);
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
                ownership.try_emplace(item, retained->second);
            }
        }

        retained_item_map.clear();

        if(error)
        {
            rethrow_exception(error);
        }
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

    shared_ptr<control> control_collection::remove(size_t index)
    {
        auto change = owner->get_change_guard();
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
            event_data_t event{*owner, {}};
            event.data.insert(U"control", item.get_id());
            event.data.insert(U"index", static_cast<uint64_t>(index));
            owner->on_control_removed.call(*owner, event);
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
            ownership.try_emplace(&item, retained);
        }

        if(error)
        {
            rethrow_exception(error);
        }

        return retained;
    }

    shared_ptr<control> control_collection::remove(control &item)
    {
        size_t index = get_index(item);
        return remove(index);
    }

    shared_ptr<control> control_collection::remove(const u32string &name)
    {
        return remove(get_control(name));
    }

    control &control_collection::operator[](size_t index) const
    {
        return get_control(index);
    }

    control &control_collection::operator[](const u32string &name) const
    {
        return get_control(name);
    }

    const vector<control *> &control_collection::get_item_list() const
    {
        return entry_list;
    }

    control_collection::control_collection(container_control &owner) : owner(&owner)
    {
    }

    control_collection::~control_collection()
    {
        for(auto item : entry_list)
        {
            try
            {
                item->detach_parent();
            }
            catch(...)
            {
            }
        }

        entry_list.clear();
        name_map.clear();
        ownership.clear();
    }

    void control_collection::add(std::shared_ptr<control> item)
    {
        insert(entry_list.size(), std::move(item));
    }

    void control_collection::insert(size_t index, std::shared_ptr<control> item)
    {
        REQUIRE(item != nullptr, error_key_t::control_required);
        auto pointer = item.get();
        ownership.emplace(pointer, item);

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
}