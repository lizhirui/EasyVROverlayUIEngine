#include "toolbar_button.h"
#include "toolbar.h"
#include "common/error.h"
#include <string_view>
#include <utility>

using namespace std;

namespace easyvr
{
    toolbar_button::toolbar_button(const u32string &name) : control_base(name, U"toolbar_button")
    {
        REQUIRE(!name.empty(), error_key_t::property_type_mismatch, "name");
    }

    control_base *toolbar_button::get_parent() const
    {
        return owner;
    }

    void toolbar_button::dispose()
    {
        auto retained = weak_from_this().lock();

        if(owner != nullptr)
        {
            owner->button_list.remove(*this);
        }

        control_base::dispose();
    }

    void toolbar_button::refresh_owner()
    {
        if(owner != nullptr)
        {
            owner->refresh_button(*this);
        }
    }

    const shared_ptr<const drawing_image> &toolbar_button::get_icon() const
    {
        return icon;
    }

    void toolbar_button::set_icon(shared_ptr<const drawing_image> value)
    {
        auto change = get_change_guard();

        if(icon != value)
        {
            icon = move(value);
            refresh_owner();
            event_data_t event{*this, {}, U"icon_changed"};
            on_icon_changed.call(*this, event);
        }
    }

    bool toolbar_button::get_separator() const
    {
        return separator;
    }

    void toolbar_button::set_separator(bool value)
    {
        auto change = get_change_guard();

        if(separator != value)
        {
            separator = value;
            refresh_owner();
        }
    }

    bool toolbar_button::get_enabled() const
    {
        return enabled;
    }

    void toolbar_button::set_enabled(bool value)
    {
        auto change = get_change_guard();
        enabled = value;
        refresh_owner();
    }

    const u32string &toolbar_button::get_tooltip_text() const
    {
        return tooltip_text;
    }

    void toolbar_button::set_tooltip_text(const u32string &value)
    {
        auto change = get_change_guard();
        tooltip_text = value;
        refresh_owner();
    }

    void toolbar_button::get_property_container(property_container &result) const
    {
        control_base::get_property_container(result);

        visit_property_table([&](u32string_view name, auto getter, auto)
        {
            get_registered_property(*this, result, name, getter);
        });
    }

    void toolbar_button::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        control_base::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, name, getter, setter);
            });
        });
    }
}