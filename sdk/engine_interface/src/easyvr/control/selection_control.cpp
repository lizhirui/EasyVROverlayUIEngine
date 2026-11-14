#include "selection_control.h"
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    selection_control::selection_control(const u32string &name, const u32string &type) : text_control(name, type)
    {
    }

    bool selection_control::get_clear_selection_on_blank_click() const
    {
        return clear_selection_on_blank_click;
    }

    void selection_control::set_clear_selection_on_blank_click(bool value)
    {
        auto change = get_change_guard();
        clear_selection_on_blank_click = value;
    }

    bool selection_control::is_blank_at(double, double) const
    {
        return false;
    }

    void selection_control::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void selection_control::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        text_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void selection_control::process_property_change(event_data_t &event)
    {
        text_control::process_property_change(event);

        if(event.data.get_property<u32string>(U"property") == U"clear_selection_on_blank_click")
        {
            on_clear_selection_on_blank_click_changed.call(*this, event);
        }
    }
}