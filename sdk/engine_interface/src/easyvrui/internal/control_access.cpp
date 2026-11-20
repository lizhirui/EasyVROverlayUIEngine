#include "control_access.h"
#include "easyvrui/control/numericupdown.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/window.h"
#include <cstddef>
#include <memory>
#include <vector>

namespace easyvrui
{
    bool control_access::is_modal(const window &source)
    {
        return source.dialog;
    }

    std::shared_ptr<control_base> control_access::get_retained_owner(control_base &source)
    {
        return source.get_retained_owner();
    }

    void control_access::render(const control &source, render_context &context)
    {
        source.render(context);
    }

    void control_access::render_overlay(const control &source, render_context &context)
    {
        source.render_overlay(context);
    }

    void control_access::process_input(control_base &destination, control_input_event_args_t &event)
    {
        destination.process_input(event);
    }

    event_container<controller_event_args_t> &control_access::get_controller_input_event(control_base &source)
    {
        return source.on_controller_input;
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

    std::vector<control *> control_access::get_active_control_list(const container_control &source)
    {
        return source.get_active_control_list();
    }

    bool control_access::is_control_active(const container_control &source, const control &item)
    {
        return source.is_control_active(item);
    }

    std::optional<rectangle_t> control_access::get_managed_control_rectangle(const container_control &source, const control &item, const rectangle_t &rectangle)
    {
        return source.get_managed_control_rectangle(item, rectangle);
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