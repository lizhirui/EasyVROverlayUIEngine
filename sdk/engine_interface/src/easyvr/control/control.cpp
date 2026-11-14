#include "control.h"
#include "core/ui_runtime.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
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
        auto change = get_change_guard();
        REQUIRE((value.width > 0u) && (value.height > 0u), error_key_t::positive_rect_required);
        rect = value;
    }

    uint32_t control::get_background_color() const
    {
        return background_color;
    }

    void control::set_background_color(uint32_t value)
    {
        auto change = get_change_guard();
        background_color = value;
    }

    bool control::get_visible() const
    {
        return visible;
    }

    void control::set_visible(bool value)
    {
        auto change = get_change_guard();
        visible = value;
    }

    bool control::get_enabled() const
    {
        return enabled;
    }

    void control::set_enabled(bool value)
    {
        auto change = get_change_guard();
        enabled = value;
    }

    uint64_t control::get_tab_index() const
    {
        return tab_index;
    }

    void control::set_tab_index(uint64_t value)
    {
        auto change = get_change_guard();
        tab_index = value;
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

    void control::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        control_base::get_property_container(result);
    }

    void control::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        control_base::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void control::process_property_change(event_data_t &event)
    {
        control_base::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"background_color")
        {
            on_background_color_changed.call(*this, event);
        }

        if(key == U"visible")
        {
            on_visible_changed.call(*this, event);
        }

        if(key == U"enabled")
        {
            on_enabled_changed.call(*this, event);
        }

        if(key == U"tab_index")
        {
            on_tab_index_changed.call(*this, event);
        }

        if(key == U"rect")
        {
            const auto &previous = event.data.get_property<rectangle_t>(U"old");
            const auto &current = event.data.get_property<rectangle_t>(U"new");

            if((previous.left != current.left) || (previous.top != current.top))
            {
                event_data_t moved{*this, event.data, U"moved"};
                on_moved.call(*this, moved);
            }

            if((previous.width != current.width) || (previous.height != current.height))
            {
                event_data_t resized{*this, event.data, U"size_changed"};
                on_size_changed.call(*this, resized);
            }
        }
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
        set_visible(true);
    }

    void control::hide()
    {
        set_visible(false);
    }

    void control::focus()
    {
        set_focus_target_index(0u);
        get_runtime().set_focus(get_id());
    }

    void control::activate()
    {
        get_runtime().activate_control(get_id(), U"program", 0.0, 0.0);
    }
}