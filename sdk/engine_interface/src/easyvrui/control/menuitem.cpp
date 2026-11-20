#include "menuitem.h"
#include "easyvrui/common/require.h"
#include "core/ui_runtime.h"
#include <memory>
#include <string>
#include <utility>

namespace easyvrui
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
        auto retained_owner = get_retained_owner();
        auto previous = text;
        text = value;
        notify_property_changed(U"text", previous, text, &on_text_changed);
    }

    const shared_ptr<const drawing_image> &menuitem::get_icon() const
    {
        return icon;
    }

    void menuitem::set_icon(shared_ptr<const drawing_image> value)
    {
        auto retained_owner = get_retained_owner();

        if(icon != value)
        {
            icon = move(value);
            invalidate();
            get_runtime().emit_event(*this, control_input_type_t::none, on_icon_changed);
        }
    }

    const u32string &menuitem::get_shortcut() const
    {
        return shortcut;
    }

    void menuitem::set_shortcut(const u32string &value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = shortcut;
        shortcut = value;
        notify_property_changed(U"shortcut", previous, shortcut, &on_shortcut_changed);
    }

    bool menuitem::get_checkable() const
    {
        return checkable;
    }

    void menuitem::set_checkable(bool value)
    {
        auto retained_owner = get_retained_owner();
        bool previous_checkable = checkable;
        bool previous_checked = checked;
        checkable = value;

        if(!value)
        {
            checked = false;
        }

        bool next_checked = checked;
        notify_property_changed(U"checkable", previous_checkable, value, &on_checkable_changed);
        notify_property_changed(U"checked", previous_checked, next_checked, &on_checked_changed);
    }

    bool menuitem::get_checked() const
    {
        return checked;
    }

    void menuitem::set_checked(bool value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = checked;
        REQUIRE(!value || checkable);
        checked = value;
        notify_property_changed(U"checked", previous, checked, &on_checked_changed);
    }

    bool menuitem::get_separator() const
    {
        return separator;
    }

    void menuitem::set_separator(bool value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = separator;
        separator = value;
        notify_property_changed(U"separator", previous, separator, &on_separator_changed);
    }
}