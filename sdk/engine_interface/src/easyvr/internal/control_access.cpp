#include "control_access.h"
#include "easyvr/control/numericupdown.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/window.h"

namespace easyvr
{
    void control_access::get_property_container(const control_base &source, property_container &result)
    {
        source.get_property_container(result);
    }

    void control_access::set_property_container(control_base &destination, const property_container &value, property_error_list_t *error_list)
    {
        destination.set_property_container(value, error_list);
    }

    void control_access::render(const control &source, render_context &context)
    {
        source.render(context);
    }

    void control_access::render_overlay(const control &source, render_context &context)
    {
        source.render_overlay(context);
    }

    void control_access::process_input(control_base &destination, event_data_t &event)
    {
        destination.process_input(event);
    }

    text_editor *control_access::get_editor(control_base &source)
    {
        return source.get_editor();
    }

    const text_editor *control_access::get_editor(const control_base &source)
    {
        return source.get_editor();
    }

    rectangle_t control_access::get_input_rectangle(const control &source)
    {
        return source.get_input_rectangle();
    }

    double control_access::get_content_top(const control &source)
    {
        return source.get_content_top();
    }

    std::optional<rectangle_t> control_access::get_managed_child_rectangle(const container_control &source, const control &child, const rectangle_t &rectangle)
    {
        return source.get_managed_child_rectangle(child, rectangle);
    }

    render_rectangle_t control_access::get_menu_rectangle(const window &source)
    {
        return source.get_menu_rectangle();
    }

    size_t control_access::get_focus_target_count(const control &source)
    {
        return source.get_focus_target_count();
    }

    size_t control_access::get_focus_target_index(const control &source)
    {
        return source.get_focus_target_index();
    }

    void control_access::set_focus_target_index(control &destination, size_t value)
    {
        destination.set_focus_target_index(value);
    }

    size_t control_access::get_focus_target_at(const tabcontrol &source, double left, double top)
    {
        return source.get_focus_target_at(left, top);
    }

    size_t control_access::get_focus_target_at(const numericupdown &source, double left, double top)
    {
        return source.get_focus_target_at(left, top);
    }
}