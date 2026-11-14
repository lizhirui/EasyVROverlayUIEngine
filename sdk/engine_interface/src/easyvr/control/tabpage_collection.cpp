#include "tabpage_collection.h"
#include "tabpage.h"
#include "tabcontrol.h"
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

    tabpage_collection::tabpage_collection(tabcontrol &owner) : owner(&owner)
    {
    }

    void tabpage_collection::insert(size_t index, tabpage &page, const u32string &text)
    {
        if(name_map.contains(page.get_name()))
        {
            fail(error_key_t::duplicate_tabpage_name, convert_u32str_to_str(page.get_name()));
        }

        auto change = owner->get_change_guard();
        index = min(index, entry_list.size());
        name_map.emplace(page.get_name(), &page);

        try
        {
            entry_list.insert(entry_list.begin() + static_cast<ptrdiff_t>(index), tabpage_entry_t{&page, text});
        }
        catch(...)
        {
            name_map.erase(page.get_name());
            throw;
        }

        try
        {
            page.attach_parent(*owner);
        }
        catch(...)
        {
            entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
            name_map.erase(page.get_name());

            if(page.get_parent() == owner)
            {
                try
                {
                    page.detach_parent();
                }
                catch(...)
                {
                }
            }

            throw;
        }

        owner->handle_page_inserted(index);
        owner->invalidate();
        event_data_t event{*owner, {}};
        event.data.insert(U"page", page.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        event.data.insert(U"text", text);
        owner->on_page_added.call(*owner, event);
    }

    void tabpage_collection::add(tabpage &page, const u32string &text)
    {
        insert(entry_list.size(), page, text);
    }

    void tabpage_collection::clear()
    {
        auto change = owner->get_change_guard();
        auto removed_item_list = std::move(entry_list);
        auto retained_item_map = std::move(ownership);
        exception_ptr error;
        entry_list.clear();
        name_map.clear();
        ownership.clear();
        owner->handle_page_list_cleared();

        for(size_t index = removed_item_list.size();index > 0u;index--)
        {
            auto page = removed_item_list[index - size_t{1u}].page;
            auto retained = retained_item_map.find(page);

            try
            {
                page->detach_parent();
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
                event.data.insert(U"page", page->get_id());
                event.data.insert(U"index", static_cast<uint64_t>(index - size_t{1u}));
                owner->on_page_removed.call(*owner, event);
            }
            catch(...)
            {
                if(!error)
                {
                    error = current_exception();
                }
            }

            if((retained != retained_item_map.end()) && contains(*page))
            {
                ownership.try_emplace(page, retained->second);
            }
        }

        retained_item_map.clear();

        if(error)
        {
            rethrow_exception(error);
        }
    }

    size_t tabpage_collection::get_size() const
    {
        return entry_list.size();
    }

    bool tabpage_collection::is_empty() const
    {
        return entry_list.empty();
    }

    bool tabpage_collection::contains(const tabpage &page) const
    {
        auto found = name_map.find(page.get_name());
        return (found != name_map.end()) && (found->second == &page);
    }

    bool tabpage_collection::contains(const u32string &name) const
    {
        return name_map.contains(name);
    }

    tabpage &tabpage_collection::get_page(size_t index) const
    {
        return *entry_list.at(index).page;
    }

    tabpage &tabpage_collection::get_page(const u32string &name) const
    {
        return *name_map.at(name);
    }

    size_t tabpage_collection::get_index(const tabpage &page) const
    {
        auto found = ranges::find_if(entry_list, [&page](const tabpage_entry_t &entry)
        {
            return entry.page == &page;
        });

        if(found == entry_list.end())
        {
            fail(error_key_t::item_not_in_collection);
        }

        return static_cast<size_t>(distance(entry_list.begin(), found));
    }

    shared_ptr<tabpage> tabpage_collection::remove(size_t index)
    {
        auto change = owner->get_change_guard();
        tabpage &page = get_page(index);
        auto retained = ownership.contains(&page) ? ownership.at(&page) : shared_ptr<tabpage>{};
        exception_ptr error;

        if(static_cast<int64_t>(retained.use_count()) == int64_t{0})
        {
            retained = dynamic_pointer_cast<tabpage>(page.weak_from_this().lock());
        }

        if(!retained)
        {
            retained = shared_ptr<tabpage>(shared_ptr<tabpage>{}, &page);
        }

        entry_list.erase(entry_list.begin() + static_cast<ptrdiff_t>(index));
        name_map.erase(page.get_name());
        ownership.erase(&page);
        owner->handle_page_removed(index);

        try
        {
            page.detach_parent();
        }
        catch(...)
        {
            error = current_exception();
        }

        try
        {
            event_data_t event{*owner, {}};
            event.data.insert(U"page", page.get_id());
            event.data.insert(U"index", static_cast<uint64_t>(index));
            owner->on_page_removed.call(*owner, event);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(contains(page) && (static_cast<int64_t>(retained.use_count()) > int64_t{0}))
        {
            ownership.try_emplace(&page, retained);
        }

        if(error)
        {
            rethrow_exception(error);
        }

        return retained;
    }

    shared_ptr<tabpage> tabpage_collection::remove(tabpage &page)
    {
        return remove(get_index(page));
    }

    shared_ptr<tabpage> tabpage_collection::remove(const u32string &name)
    {
        return remove(get_page(name));
    }

    tabpage &tabpage_collection::operator[](size_t index) const
    {
        return get_page(index);
    }

    tabpage &tabpage_collection::operator[](const u32string &name) const
    {
        return get_page(name);
    }

    const u32string &tabpage_collection::get_text(size_t index) const
    {
        return entry_list.at(index).text;
    }

    const u32string &tabpage_collection::get_text(const tabpage &page) const
    {
        return get_text(get_index(page));
    }

    void tabpage_collection::set_text(size_t index, const u32string &text)
    {
        auto change = owner->get_change_guard();
        auto previous = entry_list.at(index).text;
        entry_list.at(index).text = text;
        owner->invalidate();
        event_data_t event{*owner, {}};
        event.data.insert(U"old", previous);
        event.data.insert(U"new", text);
        event.data.insert(U"page", entry_list.at(index).page->get_id());
        owner->on_page_text_changed.call(*owner, event);
    }

    void tabpage_collection::set_text(tabpage &page, const u32string &text)
    {
        set_text(get_index(page), text);
    }

    const vector<tabpage_entry_t> &tabpage_collection::get_item_list() const
    {
        return entry_list;
    }

    tabpage_collection::~tabpage_collection()
    {
        for(const auto &entry : entry_list)
        {
            try
            {
                entry.page->detach_parent();
            }
            catch(...)
            {
            }
        }

        entry_list.clear();
        name_map.clear();
        ownership.clear();
    }

    void tabpage_collection::add(std::shared_ptr<tabpage> page, const u32string &text)
    {
        insert(entry_list.size(), std::move(page), text);
    }

    void tabpage_collection::insert(size_t index, std::shared_ptr<tabpage> page, const u32string &text)
    {
        REQUIRE(page != nullptr, error_key_t::tabpage_required);
        auto pointer = page.get();
        ownership.emplace(pointer, page);

        try
        {
            insert(index, *pointer, text);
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