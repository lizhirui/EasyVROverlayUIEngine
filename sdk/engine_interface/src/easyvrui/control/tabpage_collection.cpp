#include "tabpage_collection.h"
#include "easyvrui/common/require.h"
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

    void tabpage_collection::notify_selection_changed(int64_t previous, int64_t next, bool page_changed)
    {
        auto tab_control = static_cast<tabcontrol *>(&get_owner());
        auto changed = tab_control->notify_property_changed(U"selected_index", previous, next, &tab_control->on_selected_index_changed);

        if(changed || page_changed)
        {
            event_args_t event;
            tab_control->on_selection_changed.call(*tab_control, event);
        }
    }

    void tabpage_collection::notify_control_added(control &item, size_t index)
    {
        auto tab_control = static_cast<tabcontrol *>(&get_owner());

        if(&tab_control->get_page_list() != this)
        {
            return;
        }

        int64_t previous_selected = tab_control->get_selected_index();
        tab_control->handle_page_inserted(index);
        int64_t next_selected = tab_control->get_selected_index();
        tabpage_event_args_t event{{}, &static_cast<tabpage &>(item), index};
        tab_control->on_page_added.call(*tab_control, event);
        tab_control->refresh_layout();
        notify_selection_changed(previous_selected, next_selected);
    }

    void tabpage_collection::notify_control_removed(control &item, size_t index, bool)
    {
        auto tab_control = static_cast<tabcontrol *>(&get_owner());
        tabpage_event_args_t event{{}, &static_cast<tabpage &>(item), index};
        tab_control->on_page_removed.call(*tab_control, event);
    }

    tabpage_collection::~tabpage_collection()
    {
        auto tab_control = static_cast<tabcontrol *>(&get_owner());

        if(&tab_control->get_page_list() == this)
        {
            tab_control->selected_index = tabcontrol::NO_SELECTION_INDEX;
        }

        release_control_list();
    }

    void tabpage_collection::insert(size_t index, control &page)
    {
        REQUIRE(dynamic_cast<tabpage *>(&page) != nullptr, error_key_t::tabpage_required);

        if(contains(page.get_name()))
        {
            fail(error_key_t::duplicate_tabpage_name, convert_u32str_to_str(page.get_name()));
        }

        control_collection::insert(index, page);
    }

    void tabpage_collection::insert(size_t index, shared_ptr<control> page)
    {
        REQUIRE(page != nullptr, error_key_t::tabpage_required);
        REQUIRE(dynamic_cast<tabpage *>(page.get()) != nullptr, error_key_t::tabpage_required);

        if(contains(page->get_name()))
        {
            fail(error_key_t::duplicate_tabpage_name, convert_u32str_to_str(page->get_name()));
        }

        control_collection::insert(index, move(page));
    }

    shared_ptr<control> tabpage_collection::remove(size_t index)
    {
        auto tab_control = static_cast<tabcontrol *>(&get_owner());

        if(&tab_control->get_page_list() != this)
        {
            return control_collection::remove(index);
        }

        auto retained_owner = control_access::get_retained_owner(*tab_control);
        control &page = get_control(index);
        auto retained_page = control_access::get_retained_owner(page);
        int64_t previous_selected = tab_control->get_selected_index();
        tab_control->handle_page_removed(index, get_size() - size_t{1u});
        int64_t next_selected = tab_control->get_selected_index();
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
            tab_control->refresh_layout();
            bool page_changed = (previous_selected >= 0) && (static_cast<size_t>(previous_selected) == index);
            notify_selection_changed(previous_selected, next_selected, page_changed);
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
        auto tab_control = static_cast<tabcontrol *>(&get_owner());

        if(&tab_control->get_page_list() != this)
        {
            control_collection::clear();
            return;
        }

        auto retained_owner = control_access::get_retained_owner(*tab_control);
        int64_t previous_selected = tab_control->get_selected_index();
        tab_control->handle_page_list_cleared();
        int64_t next_selected = tab_control->get_selected_index();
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
            tab_control->refresh_layout();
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

    tabpage &tabpage_collection::operator[](size_t index) const
    {
        return get_page(index);
    }

    tabpage &tabpage_collection::operator[](const u32string &name) const
    {
        return get_page(name);
    }
}