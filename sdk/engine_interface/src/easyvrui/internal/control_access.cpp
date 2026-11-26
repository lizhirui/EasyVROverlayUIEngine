#include "control_access.h"
#include "easyvrui/control/menubar.h"
#include "easyvrui/control/numericupdown.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/window.h"
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

namespace easyvrui
{
    int32_t control_access::visit_owned_control(const control_base &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context)
    {
        if(source.owner_thread != std::this_thread::get_id())
        {
            return 0;
        }

        if(auto surface = dynamic_cast<const window *>(&source); surface && (surface->menu.use_count() == 1L))
        {
            int32_t status = visit(surface->menu, context);

            if(status != 0)
            {
                return status;
            }
        }

        const control_collection *collection = nullptr;

        if(auto tabs = dynamic_cast<const tabcontrol *>(&source))
        {
            collection = &tabs->page_list;
        }
        else if(auto owner = dynamic_cast<const container_control *>(&source))
        {
            collection = owner->control_list.get();
        }

        return collection ? visit_owned_control(*collection, visit, context) : 0;
    }

    int32_t control_access::visit_owned_control(const control_collection &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context)
    {
        if(source.owner->owner_thread != std::this_thread::get_id())
        {
            return 0;
        }

        const auto *surface = dynamic_cast<const window *>(source.owner);

        for(const auto &[item, owned] : source.ownership)
        {
            bool same_menu_owner = ((surface && (surface->control_list.get() == &source)) && (surface->menu.get() == item)) && (!surface->menu.owner_before(owned) && !owned.owner_before(surface->menu));
            // The window's menu field and control list can share one trampoline reference.

            if(owned.use_count() == (same_menu_owner ? 2L : 1L))
            {
                int32_t status = visit(owned, context);

                if(status != 0)
                {
                    return status;
                }
            }
        }

        return 0;
    }

    bool control_access::is_modal(const window &source)
    {
        return source.dialog;
    }

    std::shared_ptr<control_base> control_access::get_retained_owner(control_base &source)
    {
        return source.get_retained_owner();
    }

    std::weak_ptr<uint8_t> control_access::get_dispatch_token(const control_base &source)
    {
        return source.dispatch_token;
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