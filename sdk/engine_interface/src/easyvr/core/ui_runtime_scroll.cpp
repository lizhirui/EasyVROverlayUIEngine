#include "ui_runtime.h"
#include "ui_runtime_state.h"
#include "control/item_collection.h"
#include "control/item_control.h"
#include "control/listbox.h"
#include "control/textbox.h"
#include "control/text_editor.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

namespace easyvr
{
    using namespace std;

    bool ui_runtime::begin_scrollbar_drag(control &item, double left, double top)
    {
        auto rectangle = get_absolute_rect(item);
        double local_left = left - static_cast<double>(rectangle.left);
        double local_top = top - static_cast<double>(rectangle.top);

        if(auto list = dynamic_cast<listbox *>(&item))
        {
            return list->begin_scrollbar_drag(local_left, local_top);
        }

        auto editor = item.get_editor();
        return editor && editor->begin_scrollbar_drag(local_left, local_top);
    }

    void ui_runtime::update_scrollbar_drag(control &item, double left, double top)
    {
        auto rectangle = get_absolute_rect(item);
        double local_left = left - static_cast<double>(rectangle.left);
        double local_top = top - static_cast<double>(rectangle.top);

        if(auto list = dynamic_cast<listbox *>(&item))
        {
            list->update_scrollbar_drag(local_left, local_top);
        }
        else if(auto editor = item.get_editor())
        {
            editor->update_scrollbar_drag(local_left, local_top);
        }
    }

    void ui_runtime::end_scrollbar_drag(control &item)
    {
        if(auto list = dynamic_cast<listbox *>(&item))
        {
            list->end_scrollbar_drag();
        }
        else if(auto editor = item.get_editor())
        {
            editor->end_scrollbar_drag();
        }
    }

    double ui_runtime::get_pointer_scroll_speed(const u32string &hand) const
    {
        auto found = state->controller_input_map.find(hand);

        if((found == state->controller_input_map.end()) || (found->second.trigger || found->second.grip))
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

    shared_ptr<control> ui_runtime::get_pointer_scroll_target(const u32string &hand) const
    {
        const auto &pointer = pointer_map.at(hand);

        if(((pointer.capture || !pointer.hover) || pointer.hover->blocked) || (get_pointer_scroll_speed(hand) == 0.0))
        {
            return nullptr;
        }

        auto target = get_widget(pointer.hover->control);

        if(!target || !is_interactable(*target))
        {
            return nullptr;
        }

        if(auto list = dynamic_pointer_cast<listbox>(target))
        {
            uint64_t count = static_cast<uint64_t>(list->item_list.get_size());
            uint64_t visible = get_visible_row_count(*list);
            uint64_t maximum = (count > visible) ? (count - visible) : uint64_t{0u};
            double speed = get_pointer_scroll_speed(hand);
            bool can_scroll = (speed < 0.0) ? (list->get_scroll_offset() > 0u) : (list->get_scroll_offset() < maximum);
            return (list->get_vertical_scrollbar_visible() && can_scroll) ? target : nullptr;
        }

        if(auto field = dynamic_pointer_cast<textbox>(target); (field && field->get_multiline()) && field->get_vertical_scrollbar_visible())
        {
            auto editor = field->get_editor();
            double speed = get_pointer_scroll_speed(hand);
            bool can_scroll = (speed < 0.0) ? (editor->get_scroll_y() > 0.0) : (editor->get_scroll_y() < editor->get_maximum_scroll_y());
            return can_scroll ? target : nullptr;
        }

        return nullptr;
    }

    bool ui_runtime::get_has_pointer_scroll() const
    {
        for(const auto &hand : {LEFT_HAND_NAME, RIGHT_HAND_NAME})
        {
            if(get_pointer_scroll_target(hand))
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
            auto target = get_pointer_scroll_target(hand);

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
            double speed = get_pointer_scroll_speed(hand);
            double distance = speed * clamp(duration, 0.0, JOYSTICK_SCROLL_MAXIMUM_ELAPSED);

            if(auto list = dynamic_pointer_cast<listbox>(target))
            {
                if((scroll.remainder * speed) < 0.0)
                {
                    scroll.remainder = 0.0;
                }

                double row_height = static_cast<double>(list->get_row_height());
                scroll.remainder += distance / row_height;
                int32_t step = static_cast<int32_t>(trunc(scroll.remainder));
                scroll.remainder -= static_cast<double>(step);

                if(step != 0)
                {
                    handle_pointer_scroll(hand, step);
                }
            }
            else if(auto editor = target->get_editor())
            {
                editor->scroll_by(0.0, distance);
            }
        }
    }
}