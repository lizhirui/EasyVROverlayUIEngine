#include "menuitem.h"
#include "menubar.h"
#include "core/ui_runtime.h"
#include <string_view>
#include <utility>

namespace easyvr
{
    using namespace std;

    menuitem::menuitem(const u32string &name) : menu_container(name, U"menuitem"), text(name)
    {
    }

    const u32string &menuitem::get_text() const
    {
        return text;
    }

    void menuitem::set_text(const u32string &value)
    {
        auto change = get_change_guard();
        text = value;
    }

    const shared_ptr<const drawing_image> &menuitem::get_icon() const
    {
        return icon;
    }

    void menuitem::set_icon(shared_ptr<const drawing_image> value)
    {
        auto change = get_change_guard();

        if(icon != value)
        {
            icon = move(value);
            invalidate();
            get_runtime().emit_event(*this, U"icon_changed", on_icon_changed);
        }
    }

    const u32string &menuitem::get_shortcut() const
    {
        return shortcut;
    }

    void menuitem::set_shortcut(const u32string &value)
    {
        auto change = get_change_guard();
        shortcut = value;
    }

    bool menuitem::get_checkable() const
    {
        return checkable;
    }

    void menuitem::set_checkable(bool value)
    {
        auto change = get_change_guard();
        checkable = value;

        if(!value)
        {
            checked = false;
        }
    }

    bool menuitem::get_checked() const
    {
        return checked;
    }

    void menuitem::set_checked(bool value)
    {
        auto change = get_change_guard();
        REQUIRE(!value || checkable);
        checked = value;
    }

    bool menuitem::get_separator() const
    {
        return separator;
    }

    void menuitem::set_separator(bool value)
    {
        auto change = get_change_guard();
        separator = value;
    }

    menuitem_collection &menuitem::get_submenu()
    {
        return item_list;
    }

    const menuitem_collection &menuitem::get_submenu() const
    {
        return item_list;
    }

    void menuitem::get_property_container(property_container &result) const
    {
        menu_container::get_property_container(result);

        visit_property_table([&](u32string_view name, auto getter, auto)
        {
            get_registered_property(*this, result, name, getter);
        });
    }

    void menuitem::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        menu_container::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, name, getter, setter);
            });
        });
    }

    void menuitem::process_property_change(event_data_t &event)
    {
        menu_container::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(auto bar = get_menubar())
        {
            bar->notify_structure_changed();
        }

        if(key == U"text")
        {
            on_text_changed.call(*this, event);
        }
        else if(key == U"shortcut")
        {
            on_shortcut_changed.call(*this, event);
        }
        else if(key == U"checkable")
        {
            on_checkable_changed.call(*this, event);
        }
        else if(key == U"checked")
        {
            on_checked_changed.call(*this, event);
        }
        else if(key == U"separator")
        {
            on_separator_changed.call(*this, event);
        }
    }
}