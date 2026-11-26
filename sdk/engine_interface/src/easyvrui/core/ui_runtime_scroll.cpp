#include "ui_runtime.h"
#include "control/menu_container.h"
#include "control/menubar.h"
#include "ui_runtime_state.h"
#include "control/datetime_selector.h"
#include "control/grid.h"
#include "control/item_collection.h"
#include "control/item_control.h"
#include "control/listbox.h"
#include "control/listview.h"
#include "control/scrollpanel.h"
#include "control/textbox.h"
#include "control/text_editor.h"
#include "control/treeview.h"
#include "control/window.h"
#include "common/text_encoding.h"
#include "render/render_style.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <string>

namespace easyvrui
{
    using namespace std;

    bool ui_runtime::begin_scrollbar_drag(control &item, double left, double top)
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(item);
        double local_left = left - rectangle.left;
        double local_top = top - rectangle.top;

        if(auto list = dynamic_cast<listbox *>(&item))
        {
            return list->begin_scrollbar_drag(local_left, local_top);
        }

        if(auto view = dynamic_cast<listview *>(&item))
        {
            return view->begin_scrollbar_drag(local_left, local_top);
        }

        if(auto tree = dynamic_cast<treeview *>(&item))
        {
            return tree->begin_scrollbar_drag(local_left, local_top);
        }

        if(auto table = dynamic_cast<grid *>(&item))
        {
            return table->begin_scrollbar_drag(local_left, local_top);
        }

        if(auto editor = item.get_editor())
        {
            return editor->begin_scrollbar_drag(local_left, local_top);
        }

        if(auto custom = dynamic_cast<item_control *>(&item))
        {
            return custom->begin_scrollbar_drag(local_left, local_top);
        }

        return false;
    }

    void ui_runtime::update_scrollbar_drag(control &item, double left, double top)
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(item);
        double local_left = left - rectangle.left;
        double local_top = top - rectangle.top;

        if(auto list = dynamic_cast<listbox *>(&item))
        {
            list->update_scrollbar_drag(local_left, local_top);
        }
        else if(auto view = dynamic_cast<listview *>(&item))
        {
            view->update_scrollbar_drag(local_left, local_top);
        }
        else if(auto tree = dynamic_cast<treeview *>(&item))
        {
            tree->update_scrollbar_drag(local_left, local_top);
        }
        else if(auto table = dynamic_cast<grid *>(&item))
        {
            table->update_scrollbar_drag(local_left, local_top);
        }
        else if(auto editor = item.get_editor())
        {
            editor->update_scrollbar_drag(local_left, local_top);
        }
        else if(auto custom = dynamic_cast<item_control *>(&item))
        {
            custom->update_scrollbar_drag(local_left, local_top);
        }
    }

    void ui_runtime::end_scrollbar_drag(control &item)
    {
        if(auto list = dynamic_cast<listbox *>(&item))
        {
            list->end_scrollbar_drag();
        }
        else if(auto view = dynamic_cast<listview *>(&item))
        {
            view->end_scrollbar_drag();
        }
        else if(auto tree = dynamic_cast<treeview *>(&item))
        {
            tree->end_scrollbar_drag();
        }
        else if(auto table = dynamic_cast<grid *>(&item))
        {
            table->end_scrollbar_drag();
        }
        else if(auto editor = item.get_editor())
        {
            editor->end_scrollbar_drag();
        }
        else if(auto custom = dynamic_cast<item_control *>(&item))
        {
            custom->end_scrollbar_drag();
        }
    }

    double ui_runtime::get_pointer_handle_speed(const u32string &hand) const
    {
        const auto &pointer = pointer_map.at(hand);
        auto found = state->controller_input_map.find(hand);

        if(((!pointer.capture || !pointer.down) || pointer.release_required) || ((found == state->controller_input_map.end()) || !found->second.trigger))
        {
            return 0.0;
        }

        bool curvature = pointer.capture->target == interaction_target_t::curvature_adjust;
        bool scale = pointer.capture->target == interaction_target_t::scale;
        auto item = get_window_by_id(pointer.capture->window);

        if(((!curvature && !scale) || ((!item || !is_interactable(*item)) || !is_eligible(*item, hand))) || (((scale && !item->get_scalable()) || (curvature && !item->get_curvature_adjustable())) || !get_reference(*item)))
        {
            return 0.0;
        }

        uint64_t value = curvature ? found->second.joystick_x : found->second.joystick_y;
        int64_t axis = static_cast<int64_t>(min(value, static_cast<uint64_t>(implementation::controller_input_state_t::JOYSTICK_MAXIMUM)));
        int64_t delta = axis - implementation::controller_input_state_t::JOYSTICK_NEUTRAL;
        int64_t distance = abs(delta);

        if(distance <= JOYSTICK_SCROLL_DEAD_ZONE)
        {
            return 0.0;
        }

        int64_t limit = (delta > 0) ? (implementation::controller_input_state_t::JOYSTICK_MAXIMUM - implementation::controller_input_state_t::JOYSTICK_NEUTRAL) : implementation::controller_input_state_t::JOYSTICK_NEUTRAL;
        double magnitude = static_cast<double>(distance - JOYSTICK_SCROLL_DEAD_ZONE) / static_cast<double>(limit - JOYSTICK_SCROLL_DEAD_ZONE);
        return (delta > 0) ? magnitude : -magnitude;
    }

    double ui_runtime::get_maximum_handle_curvature(double physical_width)
    {
        double maximum_arc = (MAXIMUM_HANDLE_ARC_DEGREE * numbers::pi_v<double>) / 180.0;
        return nextafter(maximum_arc / physical_width, 0.0);
    }

    void ui_runtime::set_window_physical_width(window &item, double physical_width)
    {
        double logical_width = static_cast<double>(item.get_surface_rectangle().width);
        double scale = (max(MINIMUM_RESIZE_PHYSICAL_WIDTH, physical_width) * render_style::LOGICAL_PIXELS_PER_METER) / logical_width;
        double next_width = (logical_width / render_style::LOGICAL_PIXELS_PER_METER) * scale;
        double maximum_curvature = get_maximum_handle_curvature(next_width);

        if(item.get_curvature() > maximum_curvature)
        {
            item.set_curvature(maximum_curvature);
        }

        item.set_physical_scale(scale);
    }

    void ui_runtime::update_pointer_handle(const u32string &hand, double amount)
    {
        auto found = pointer_map.find(hand);

        if((found == pointer_map.end()) || !found->second.capture)
        {
            return;
        }

        auto capture = *found->second.capture;
        auto item = get_window_by_id(capture.window);
        bool curvature = capture.target == interaction_target_t::curvature_adjust;
        bool scale = capture.target == interaction_target_t::scale;

        if(((!curvature && !scale) || ((!item || !is_interactable(*item)) || !is_eligible(*item, hand))) || (((curvature && !item->get_curvature_adjustable()) || (scale && !item->get_scalable())) || !get_reference(*item)))
        {
            release(hand, true);
            return;
        }

        if(curvature)
        {
            double width = item->get_physical_width();
            double maximum_curvature = get_maximum_handle_curvature(width);
            double previous = item->get_curvature();
            double next = clamp(previous + ((amount * JOYSTICK_CURVATURE_ARC_MAXIMUM_SPEED) / width), 0.0, maximum_curvature);
            found->second.capture->curvature_changed = found->second.capture->curvature_changed || (next != previous);
            item->set_curvature(next);
            found = pointer_map.find(hand);

            if((found != pointer_map.end()) && ((found->second.capture && (found->second.capture->window == capture.window)) && (found->second.capture->target == capture.target)))
            {
                found->second.capture->curvature += item->get_curvature() - previous;
            }
        }
        else
        {
            double previous_width = item->get_physical_width();
            double factor = pow(JOYSTICK_PHYSICAL_SCALE_MAXIMUM_FACTOR_PER_SECOND, amount);
            double next_width = previous_width * factor;

            if(!isfinite(next_width))
            {
                double aspect = item->get_physical_height() / item->get_physical_width();
                next_width = nextafter(numeric_limits<double>::max() / max(render_style::LOGICAL_PIXELS_PER_METER, aspect), 0.0);
            }

            set_window_physical_width(*item, next_width);
            found = pointer_map.find(hand);

            if((found != pointer_map.end()) && ((found->second.capture && (found->second.capture->window == capture.window)) && (found->second.capture->target == capture.target)))
            {
                found->second.capture->physical_width += item->get_physical_width() - previous_width;
            }
        }
    }

    double ui_runtime::get_pointer_scroll_speed(const u32string &hand) const
    {
        auto found = state->controller_input_map.find(hand);

        if((found == state->controller_input_map.end()) || ((found->second.trigger || found->second.grip) || found->second.wheel_managed))
        {
            return 0.0;
        }

        int64_t axis = static_cast<int64_t>(found->second.joystick_y);
        int64_t delta = axis - implementation::controller_input_state_t::JOYSTICK_NEUTRAL;
        int64_t distance = abs(delta);

        if(distance <= JOYSTICK_SCROLL_DEAD_ZONE)
        {
            return 0.0;
        }

        int64_t limit = (delta > 0) ? (implementation::controller_input_state_t::JOYSTICK_MAXIMUM - implementation::controller_input_state_t::JOYSTICK_NEUTRAL) : implementation::controller_input_state_t::JOYSTICK_NEUTRAL;
        double magnitude = static_cast<double>(distance - JOYSTICK_SCROLL_DEAD_ZONE) / static_cast<double>(limit - JOYSTICK_SCROLL_DEAD_ZONE);
        return ((delta > 0) ? -magnitude : magnitude) * JOYSTICK_SCROLL_MAXIMUM_SPEED;
    }

    shared_ptr<control> ui_runtime::get_pointer_scroll_target(const u32string &hand, double speed) const
    {
        const auto &pointer = pointer_map.at(hand);

        if(((pointer.capture || !pointer.hover) || pointer.hover->blocked) || (speed == 0.0))
        {
            return nullptr;
        }

        auto target = get_widget(pointer.hover->control);

        if(auto menu = dynamic_pointer_cast<menu_container>(target))
        {
            auto bar = menu->get_menubar();
            return ((bar && is_interactable(*bar)) && bar->can_scroll_item_list(pointer.hover->left, pointer.hover->top, speed)) ? get_widget(bar->get_id()) : nullptr;
        }

        if(!target || !is_interactable(*target))
        {
            return nullptr;
        }

        if(auto selector = dynamic_pointer_cast<datetime_selector>(target); selector && selector->get_time_column(pointer.hover->left, pointer.hover->top))
        {
            return target;
        }

        if(auto list = dynamic_pointer_cast<listbox>(target))
        {
            uint64_t count = static_cast<uint64_t>(list->get_item_list().get_size());
            uint64_t visible = get_visible_row_count(*list);
            uint64_t maximum = (count > visible) ? (count - visible) : uint64_t{0u};
            bool can_scroll = (speed < 0.0) ? (list->get_scroll_offset() > 0u) : (list->get_scroll_offset() < maximum);

            if(list->get_vertical_scrollbar_visible() && can_scroll)
            {
                return target;
            }
        }

        if(auto view = dynamic_pointer_cast<listview>(target))
        {
            uint64_t maximum = view->get_maximum_scroll_offset();
            bool can_scroll = (speed < 0.0) ? (view->get_scroll_offset() > 0u) : (view->get_scroll_offset() < maximum);

            if(view->get_vertical_scrollbar_visible() && can_scroll)
            {
                return target;
            }
        }

        if(auto tree = dynamic_pointer_cast<treeview>(target))
        {
            bool can_scroll = (speed < 0.0) ? (tree->get_scroll_offset() > 0u) : (tree->get_scroll_offset() < tree->get_maximum_scroll_offset());

            if(tree->get_vertical_scrollbar_visible() && can_scroll)
            {
                return target;
            }
        }

        if(auto table = dynamic_pointer_cast<grid>(target))
        {
            size_t choice_count = table->get_visible_choice_count();

            if(choice_count != 0u)
            {
                return target;
            }

            bool can_scroll = (speed < 0.0) ? (table->get_scroll_offset() > 0u) : (table->get_scroll_offset() < table->get_maximum_scroll_offset());

            if(table->get_vertical_scrollbar_visible() && can_scroll)
            {
                return target;
            }
        }

        if(auto field = dynamic_pointer_cast<textbox>(target); (field && field->get_multiline()) && field->get_vertical_scrollbar_visible())
        {
            auto editor = field->get_editor();

            if(editor && ((speed < 0.0) ? (editor->get_scroll_y() > 0.0) : (editor->get_scroll_y() < editor->get_maximum_scroll_y())))
            {
                return target;
            }
        }

        if(auto custom = dynamic_pointer_cast<item_control>(target); custom && custom->get_vertical_scrollbar_visible())
        {
            uint64_t maximum = custom->get_maximum_scroll_offset();
            uint64_t offset = min(custom->get_scroll_offset(), maximum);

            if((speed < 0.0) ? (offset > 0u) : (offset < maximum))
            {
                return target;
            }
        }

        auto current = target.get();

        while(current != nullptr)
        {
            if(auto panel = dynamic_cast<scrollpanel *>(current); panel && panel->get_vertical_scrollbar_visible())
            {
                uint64_t maximum = panel->get_maximum_vertical_scroll_offset();
                uint64_t offset = min(panel->get_vertical_scroll_offset(), maximum);
                bool can_scroll = (speed < 0.0) ? (offset > 0u) : (offset < maximum);

                if(can_scroll)
                {
                    return get_widget(panel->get_id());
                }
            }

            current = dynamic_cast<control *>(current->get_parent());
        }

        return nullptr;
    }

    bool ui_runtime::get_has_pointer_scroll() const
    {
        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            if((get_pointer_handle_speed(hand) != 0.0) || get_pointer_scroll_target(hand, get_pointer_scroll_speed(hand)))
            {
                return true;
            }
        }

        return false;
    }

    void ui_runtime::update_pointer_scroll(double elapsed)
    {
        auto now = chrono::steady_clock::now();

        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            const auto &pointer = pointer_map.at(hand);
            bool handle_capture = pointer.capture && ((pointer.capture->target == interaction_target_t::scale) || (pointer.capture->target == interaction_target_t::curvature_adjust));

            if(handle_capture)
            {
                double speed = get_pointer_handle_speed(hand);

                if(speed == 0.0)
                {
                    state->pointer_scroll_map.erase(hand);
                    continue;
                }

                auto [found, inserted] = state->pointer_scroll_map.try_emplace(hand, implementation::pointer_scroll_state_t{pointer.capture->window, 0.0, now});
                auto &activity = found->second;

                if(activity.target != pointer.capture->window)
                {
                    activity = implementation::pointer_scroll_state_t{pointer.capture->window, 0.0, now};
                }

                double duration = (isfinite(elapsed) && (elapsed > 0.0)) ? elapsed : chrono::duration<double>(now - activity.updated).count();
                activity.updated = now;
                update_pointer_handle(hand, speed * max(duration, 0.0));
                continue;
            }

            double speed = get_pointer_scroll_speed(hand);
            auto target = get_pointer_scroll_target(hand, speed);

            if(!target)
            {
                state->pointer_scroll_map.erase(hand);
                continue;
            }

            uint64_t id = target->get_id();
            auto [found, inserted] = state->pointer_scroll_map.try_emplace(hand, implementation::pointer_scroll_state_t{id, 0.0, now});
            auto &scroll = found->second;

            if(inserted || (scroll.target != id))
            {
                scroll = implementation::pointer_scroll_state_t{id, 0.0, now};
                continue;
            }

            double duration = (isfinite(elapsed) && (elapsed > 0.0)) ? elapsed : chrono::duration<double>(now - scroll.updated).count();
            scroll.updated = now;
            double distance = speed * clamp(duration, 0.0, JOYSTICK_SCROLL_MAXIMUM_ELAPSED);
            double row_height = 0.0;

            if(auto list = dynamic_pointer_cast<listbox>(target))
            {
                row_height = static_cast<double>(list->get_row_height());
            }
            else if(auto view = dynamic_pointer_cast<listview>(target))
            {
                row_height = static_cast<double>(view->get_row_height());
            }
            else if(auto tree = dynamic_pointer_cast<treeview>(target))
            {
                row_height = static_cast<double>(tree->get_row_height());
            }
            else if(auto table = dynamic_pointer_cast<grid>(target))
            {
                row_height = static_cast<double>(table->get_row_height());
            }
            else if(auto bar = dynamic_pointer_cast<menubar>(target))
            {
                row_height = static_cast<double>(bar->get_row_height());
            }
            else if(dynamic_pointer_cast<datetime_selector>(target))
            {
                row_height = static_cast<double>(render_style::DEFAULT_ROW_HEIGHT);
            }

            if(row_height <= 0.0)
            {
                if(auto custom = dynamic_pointer_cast<item_control>(target))
                {
                    row_height = static_cast<double>(custom->get_row_height());
                }
            }

            if(row_height > 0.0)
            {
                if((scroll.remainder * speed) < 0.0)
                {
                    scroll.remainder = 0.0;
                }

                scroll.remainder += distance / row_height;
                int32_t step = static_cast<int32_t>(trunc(scroll.remainder));
                scroll.remainder -= static_cast<double>(step);

                if(step != 0)
                {
                    if(dynamic_pointer_cast<item_control>(target) && !dynamic_pointer_cast<listbox>(target))
                    {
                        emit_event(*target, control_input_type_t::scroll, target->on_scroll, {{"pointer", convert_u32str_to_str(hand)}, {"steps", step}});
                    }
                    else
                    {
                        handle_pointer_scroll(hand, step);
                    }
                }
            }
            else if(auto panel = dynamic_pointer_cast<scrollpanel>(target))
            {
                if((scroll.remainder * speed) < 0.0)
                {
                    scroll.remainder = 0.0;
                }

                scroll.remainder += distance / static_cast<double>(render_style::DEFAULT_ROW_HEIGHT);
                int32_t step = static_cast<int32_t>(trunc(scroll.remainder));
                scroll.remainder -= static_cast<double>(step);

                if(step != 0)
                {
                    emit_event(*panel, control_input_type_t::scroll, panel->on_scroll, {{"pointer", convert_u32str_to_str(hand)}, {"steps", step}});
                }
            }
            else if(auto editor = target->get_editor())
            {
                editor->scroll_by(0.0, distance);
            }
        }
    }
}