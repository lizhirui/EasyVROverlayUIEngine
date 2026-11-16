#include "selection_control.h"
#include <string>
#include <string_view>

namespace easyvrui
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
        auto retained_owner = get_retained_owner();
        auto previous = clear_selection_on_blank_click;
        clear_selection_on_blank_click = value;
        notify_property_changed(U"clear_selection_on_blank_click", previous, clear_selection_on_blank_click, &on_clear_selection_on_blank_click_changed);
    }

    bool selection_control::is_blank_at(double, double) const
    {
        return false;
    }
}