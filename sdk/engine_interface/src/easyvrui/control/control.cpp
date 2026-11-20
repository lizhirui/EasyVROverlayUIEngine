#include "control.h"
#include "easyvrui/common/require.h"
#include "window.h"
#include "core/ui_runtime.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace easyvrui
{
    using namespace std;

    control::control(const u32string &name) : control(name, U"control")
    {
    }

    control::control(const u32string &name, const u32string &type) : control_base(name, type)
    {
    }

    bool control::is_focusable() const
    {
        return false;
    }

    size_t control::get_focus_target_count() const
    {
        return is_focusable() ? size_t{1u} : size_t{0u};
    }

    size_t control::get_focus_target_index() const
    {
        return focus_target_index;
    }

    void control::set_focus_target_index(size_t value)
    {
        auto retained = get_retained_owner();
        REQUIRE(value < get_focus_target_count(), error_key_t::control_focus_failed);

        if(focus_target_index != value)
        {
            focus_target_index = value;
            invalidate();
        }
    }

    const rectangle_t &control::get_rect() const
    {
        return rect;
    }

    rectangle_t control::get_input_rectangle() const
    {
        return rectangle_t{0u, 0u, rect.width, rect.height};
    }

    void control::set_rect(const rectangle_t &value)
    {
        auto retained = get_retained_owner();
        REQUIRE((value.width > 0u) && (value.height > 0u), error_key_t::positive_rect_required);

        if(rect == value)
        {
            return;
        }

        auto previous = rect;
        rect = value;
        refresh_layout();
        auto current = rect;
        auto event = notify_property_changed(U"rect", previous, current);

        if(event && ((previous.left != current.left) || (previous.top != current.top)))
        {
            event_args_t moved;
            on_moved.call(*this, moved);
        }

        if(event && ((previous.width != current.width) || (previous.height != current.height)))
        {
            event_args_t resized;
            on_size_changed.call(*this, resized);
        }
    }

    uint32_t control::get_background_color() const
    {
        return background_color;
    }

    void control::set_background_color(uint32_t value)
    {
        auto retained = get_retained_owner();

        if(background_color == value)
        {
            return;
        }

        auto previous = background_color;
        background_color = value;
        notify_property_changed(U"background_color", previous, background_color, &on_background_color_changed);
    }

    bool control::get_visible() const
    {
        return visible;
    }

    void control::set_visible(bool value)
    {
        auto retained = get_retained_owner();

        if(visible == value)
        {
            return;
        }

        auto previous = visible;
        visible = value;

        if(!value)
        {
            cancel_interaction();
        }

        notify_property_changed(U"visible", previous, value, &on_visible_changed);
    }

    bool control::get_enabled() const
    {
        return enabled;
    }

    void control::set_enabled(bool value)
    {
        auto retained = get_retained_owner();

        if(enabled == value)
        {
            return;
        }

        auto previous = enabled;
        enabled = value;

        if(!value)
        {
            cancel_interaction();
        }

        notify_property_changed(U"enabled", previous, value, &on_enabled_changed);
    }

    uint64_t control::get_tab_index() const
    {
        return tab_index;
    }

    void control::set_tab_index(uint64_t value)
    {
        auto retained = get_retained_owner();

        if(tab_index == value)
        {
            return;
        }

        auto previous = tab_index;
        tab_index = value;
        notify_property_changed(U"tab_index", previous, tab_index, &on_tab_index_changed);
    }

    void control::refresh_layout()
    {
    }

    void control::cancel_interaction()
    {
        auto &runtime = get_runtime();

        if(dynamic_cast<window *>(this) != nullptr)
        {
            runtime.cancel_window(get_id());
            return;
        }

        vector<uint64_t> candidates{runtime.focus};

        for(const auto &[hand, pointer] : runtime.pointer_map)
        {
            if(pointer.capture)
            {
                candidates.push_back(pointer.capture->control);
            }

            if(pointer.hover)
            {
                candidates.push_back(pointer.hover->control);
            }
        }

        sort(candidates.begin(), candidates.end());
        candidates.erase(unique(candidates.begin(), candidates.end()), candidates.end());
        vector<uint64_t> cancelled;

        for(uint64_t id : candidates)
        {
            auto found = runtime.object_map.find(id);
            auto ancestor = (found != runtime.object_map.end()) ? found->second.get() : nullptr;

            while(ancestor != nullptr)
            {
                if(ancestor == this)
                {
                    cancelled.push_back(id);
                    break;
                }

                ancestor = ancestor->get_parent();
            }
        }

        for(uint64_t id : cancelled)
        {
            runtime.cancel_control(id);
        }
    }

    double control::get_content_top() const
    {
        return 0.0;
    }

    void control::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        bool hover = get_enabled() && context.is_hovered(*this);

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        bool focus = context.is_focused(*this);
        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
    }

    void control::render_overlay(render_context &) const
    {
    }

    control::~control()
    {
        if(!get_has_runtime())
        {
            return;
        }

        try
        {
            get_runtime().detach_control(*this);
        }
        catch(...)
        {
        }
    }

    void control::show()
    {
        auto retained = get_retained_owner();
        set_visible(true);
    }

    void control::hide()
    {
        auto retained = get_retained_owner();
        set_visible(false);
    }

    void control::focus()
    {
        auto retained = get_retained_owner();
        set_focus_target_index(0u);
        get_runtime().set_focus(get_id());
    }

    void control::activate()
    {
        auto retained = get_retained_owner();
        get_runtime().activate_control(get_id(), U"program", 0.0, 0.0);
    }

    rectangle_t control::get_absolute_rectangle() const
    {
        return get_runtime().get_absolute_rect(*this);
    }

    bool control::get_focused() const
    {
        return get_runtime().focus == get_id();
    }

    shared_ptr<window> control::get_owning_window() const
    {
        return get_runtime().get_owning_window(*this);
    }

    void control::cancel_pointer_capture(const u32string &hand)
    {
        auto retained = get_retained_owner();
        auto &runtime = get_runtime();
        auto found = runtime.pointer_map.find(hand);

        if((found != runtime.pointer_map.end()) && (found->second.capture && (found->second.capture->control == get_id())))
        {
            runtime.release(hand, true);
        }
    }

    const u32string &control::get_tooltip_text() const
    {
        return tooltip_text;
    }

    void control::set_tooltip_text(const u32string &value)
    {
        auto retained = get_retained_owner();
        auto previous = tooltip_text;
        tooltip_text = value;
        notify_property_changed(U"tooltip_text", previous, tooltip_text, &on_tooltip_text_changed);
    }

    void control::notify_viewport_changed()
    {
        auto retained_owner = get_retained_owner();
        invalidate();
        event_args_t event;
        on_viewport_changed.call(*this, event);
    }
}