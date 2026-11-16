#include "tabpage_collection.h"
#include "common/error.h"
#include "tabcontrol.h"
#include "tabpage.h"
#include "common/text_encoding.h"
#include "internal/control_access.h"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <utility>

namespace easyvrui
{
    using namespace std;

    tabpage_collection::tabpage_collection(tabcontrol &owner) : control_collection(owner)
    {
    }

    tabpage &tabpage_collection::get_page(size_t index) const
    {
        return static_cast<tabpage &>(get_control(index));
    }

    tabpage &tabpage_collection::get_page(const u32string &name) const
    {
        return static_cast<tabpage &>(get_control(name));
    }

    const u32string &tabpage_collection::get_text(size_t index) const
    {
        return title_map.at(&get_control(index));
    }

    const u32string &tabpage_collection::get_text(const tabpage &page) const
    {
        REQUIRE(contains(page), error_key_t::item_not_in_collection);
        return title_map.at(&page);
    }

    void tabpage_collection::notify_selection_changed(int64_t previous, int64_t next)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        auto changed = owner->notify_property_changed(U"selected_index", previous, next, &owner->on_selected_index_changed);

        if(changed)
        {
            event_data_t event{*owner, {}, U"selection_changed"};
            event.data.insert(U"selected", next);
            owner->on_selection_changed.call(*owner, event);
        }
    }

    void tabpage_collection::notify_control_added(control &item, size_t index)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        int64_t previous_selected = owner->get_selected_index();
        owner->handle_page_inserted(index);
        int64_t next_selected = owner->get_selected_index();
        u32string text = get_text(static_cast<const tabpage &>(item));
        event_data_t event{*owner, {}};
        event.data.insert(U"page", item.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        event.data.insert(U"text", text);
        owner->on_page_added.call(*owner, event);
        owner->refresh_layout();
        notify_selection_changed(previous_selected, next_selected);
    }

    void tabpage_collection::notify_control_removed(control &item, size_t index, bool)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        event_data_t event{*owner, {}};
        event.data.insert(U"page", item.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        owner->on_page_removed.call(*owner, event);
    }

    tabpage_collection::~tabpage_collection()
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        owner->selected_index = tabcontrol::NO_SELECTION_INDEX;
        release_control_list();
    }

    void tabpage_collection::insert(size_t index, control &page, const u32string &text)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        auto retained_owner = control_access::get_retained_owner(*owner);
        REQUIRE(dynamic_cast<tabpage *>(&page) != nullptr, error_key_t::tabpage_required);

        if(contains(page.get_name()))
        {
            fail(error_key_t::duplicate_tabpage_name, convert_u32str_to_str(page.get_name()));
        }

        title_map.insert_or_assign(&page, text);

        try
        {
            control_collection::insert(index, page);
        }
        catch(...)
        {
            if(!contains(page))
            {
                title_map.erase(&page);
            }

            throw;
        }
    }

    void tabpage_collection::insert(size_t index, shared_ptr<control> page, const u32string &text)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        auto retained_owner = control_access::get_retained_owner(*owner);
        REQUIRE(page != nullptr, error_key_t::tabpage_required);
        REQUIRE(dynamic_cast<tabpage *>(page.get()) != nullptr, error_key_t::tabpage_required);

        if(contains(page->get_name()))
        {
            fail(error_key_t::duplicate_tabpage_name, convert_u32str_to_str(page->get_name()));
        }

        auto pointer = page.get();
        title_map.insert_or_assign(pointer, text);

        try
        {
            control_collection::insert(index, page);
        }
        catch(...)
        {
            if(!contains(*pointer))
            {
                title_map.erase(pointer);
            }

            throw;
        }
    }

    void tabpage_collection::insert(size_t index, control &page)
    {
        insert(index, page, U"");
    }

    void tabpage_collection::insert(size_t index, shared_ptr<control> page)
    {
        insert(index, move(page), U"");
    }

    void tabpage_collection::add(control &page, const u32string &text)
    {
        insert(get_size(), page, text);
    }

    void tabpage_collection::add(shared_ptr<control> page, const u32string &text)
    {
        insert(get_size(), move(page), text);
    }

    shared_ptr<control> tabpage_collection::remove(size_t index)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        auto retained_owner = control_access::get_retained_owner(*owner);
        control &page = get_control(index);
        auto retained_page = control_access::get_retained_owner(page);
        int64_t previous_selected = owner->get_selected_index();
        owner->handle_page_removed(index, get_size() - size_t{1u});
        int64_t next_selected = owner->get_selected_index();
        title_map.erase(&page);
        shared_ptr<control> removed_page;
        exception_ptr error;

        try
        {
            removed_page = control_collection::remove(index);
        }
        catch(...)
        {
            error = current_exception();
        }

        try
        {
            owner->refresh_layout();
            notify_selection_changed(previous_selected, next_selected);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }

        return removed_page;
    }

    void tabpage_collection::clear()
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        auto retained_owner = control_access::get_retained_owner(*owner);
        int64_t previous_selected = owner->get_selected_index();
        auto removed_title_map = move(title_map);
        title_map.clear();
        owner->handle_page_list_cleared();
        int64_t next_selected = owner->get_selected_index();
        exception_ptr error;

        try
        {
            control_collection::clear();
        }
        catch(...)
        {
            error = current_exception();
        }

        try
        {
            owner->refresh_layout();
            notify_selection_changed(previous_selected, next_selected);
        }
        catch(...)
        {
            if(!error)
            {
                error = current_exception();
            }
        }

        if(error)
        {
            rethrow_exception(error);
        }
    }

    void tabpage_collection::set_text(size_t index, const u32string &text)
    {
        auto owner = static_cast<tabcontrol *>(&get_owner());
        auto retained_owner = control_access::get_retained_owner(*owner);
        control &page = get_control(index);
        auto previous = title_map.at(&page);

        if(previous == text)
        {
            return;
        }

        u32string next = text;
        title_map.at(&page) = next;
        uint64_t page_id = page.get_id();
        owner->refresh_layout();
        owner->invalidate();
        event_data_t event{*owner, {}};
        event.data.insert(U"old", previous);
        event.data.insert(U"new", next);
        event.data.insert(U"page", page_id);
        owner->on_page_text_changed.call(*owner, event);
    }

    void tabpage_collection::set_text(tabpage &page, const u32string &text)
    {
        set_text(get_index(page), text);
    }

    tabpage &tabpage_collection::operator[](size_t index) const
    {
        return get_page(index);
    }

    tabpage &tabpage_collection::operator[](const u32string &name) const
    {
        return get_page(name);
    }
}