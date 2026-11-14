#include "tooltip.h"
#include "window.h"
#include "common/grapheme_map.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include <algorithm>
#include <cmath>
#include <string_view>
#include <variant>

namespace easyvr
{
    using namespace std;

    tooltip::tooltip(const u32string &name) : text_control(name, U"tooltip")
    {
        rect = {0u, 0u, 0u, 0u};
        background_color = BACKGROUND_COLOR;
    }

    control *tooltip::get_target() const
    {
        auto item = get_runtime().get_widget(target_id);
        return (item && !item->get_disposed()) ? item.get() : nullptr;
    }

    void tooltip::set_target(control *value)
    {
        auto &runtime = get_runtime();
        REQUIRE((value == nullptr) || (!value->get_disposed() && (runtime.get_widget(value->get_id()).get() == value)), error_key_t::control_required);
        uint64_t next_id = value ? value->get_id() : 0u;

        if(target_id != next_id)
        {
            target_id = next_id;
            invalidate();
        }
    }

    const u32string &tooltip::get_text() const
    {
        return text;
    }

    void tooltip::set_text(const u32string &value)
    {
        auto change = get_change_guard();
        text = value;
    }

    vector<u32string> tooltip::get_line_list(render_context &context, const u32string &value, const font_t &face, double width, size_t maximum_line_count)
    {
        vector<u32string> result;
        u32string line;
        grapheme_map boundary(value);
        const auto &boundary_list = boundary.get_boundary_list();
        bool truncated = false;

        for(size_t index = 1u;index < boundary_list.size();index++)
        {
            size_t begin = static_cast<size_t>(boundary_list[index - 1u]);
            auto cluster = value.substr(begin, static_cast<size_t>(boundary_list[index]) - begin);
            bool newline = (cluster == U"\n") || ((cluster == U"\r\n") || (cluster == U"\r"));

            if(newline || (!line.empty() && (context.measure(line + cluster, face) > width)))
            {
                result.push_back(line);
                line.clear();

                if(result.size() == maximum_line_count)
                {
                    truncated = true;
                    break;
                }
            }

            if(!newline)
            {
                line += cluster;
            }
        }

        if(!truncated)
        {
            result.push_back(line);
        }
        else
        {
            auto &last = result.back();

            while(!last.empty() && (context.measure(last + U"\u2026", face) > width))
            {
                grapheme_map last_boundary(last);
                last.resize(static_cast<size_t>(last_boundary.get_previous_boundary(static_cast<uint64_t>(last.size()))));
            }

            last += U'\u2026';
        }

        return result;
    }

    void tooltip::render_tip(render_context &context, const control &target, const u32string &value, const font_t &face, uint32_t foreground, uint32_t background)
    {
        if(value.empty() || !context.is_hovered(target))
        {
            return;
        }

        const control *current = &target;
        const window *surface = nullptr;

        while(current)
        {
            if((current->get_disposed() || !current->get_visible()) || !current->get_enabled())
            {
                return;
            }

            if(auto owner = dynamic_cast<const container_control *>(current->get_parent()); owner && !owner->is_child_active(*current))
            {
                return;
            }

            surface = dynamic_cast<const window *>(current);

            if(surface)
            {
                break;
            }

            current = dynamic_cast<const control *>(current->get_parent());
        }

        if(!surface || context.is_blocked(*surface))
        {
            return;
        }

        auto body = surface->get_menu_rectangle();
        body.top = surface->get_content_top();
        body.height = max(0.0, context.get_rectangle(*surface).height - (body.top + body.left));
        double width = body.width - (TEXT_PADDING * 2.0);
        double line_height = ceil(static_cast<double>(face.size) * LINE_HEIGHT_SCALE);
        double line_count = floor((body.height - (TEXT_PADDING * 2.0)) / line_height);

        if((width <= 0.0) || (line_count < 1.0))
        {
            return;
        }

        size_t maximum_line_count = static_cast<size_t>(min(line_count, static_cast<double>(value.size() + 1u)));
        auto line_list = get_line_list(context, value, face, width, maximum_line_count);
        double text_width = 0.0;

        for(const auto &line : line_list)
        {
            text_width = max(text_width, context.measure(line, face));
        }

        auto anchor = context.get_rectangle(target);

        if((anchor.width <= 0.0) || (anchor.height <= 0.0))
        {
            return;
        }

        render_rectangle_t popup{anchor.left, (anchor.top + anchor.height) + TARGET_GAP, min(width, text_width) + (TEXT_PADDING * 2.0), (static_cast<double>(line_list.size()) * line_height) + (TEXT_PADDING * 2.0)};
        popup.left = clamp(popup.left, body.left, (body.left + body.width) - popup.width);

        if((popup.top + popup.height) > (body.top + body.height))
        {
            popup.top = (anchor.top - TARGET_GAP) - popup.height;
        }

        popup.top = clamp(popup.top, body.top, (body.top + body.height) - popup.height);
        context.push_clip(popup);
        context.fill(popup, background);
        context.outline(popup, render_style::NORMAL_OUTLINE_COLOR);
        double top = popup.top + TEXT_PADDING;

        for(const auto &line : line_list)
        {
            context.draw_text(line, face, {popup.left + TEXT_PADDING, top, popup.width - (TEXT_PADDING * 2.0), line_height}, foreground);
            top += line_height;
        }

        context.pop_clip();
    }

    void tooltip::render(render_context &) const
    {
    }

    void tooltip::render_overlay(render_context &context) const
    {
        auto target = get_target();

        if((!get_visible() || !get_enabled()) || !target)
        {
            return;
        }

        if(get_runtime().get_owning_window(*this) != get_runtime().get_owning_window(*target))
        {
            return;
        }

        render_tip(context, *target, text, get_font(), get_foreground_color(), get_background_color());
    }

    void tooltip::get_property_container(property_container &result) const
    {
        text_control::get_property_container(result);

        visit_property_table([&](u32string_view name, auto getter, auto)
        {
            get_registered_property(*this, result, name, getter);
        });
    }

    void tooltip::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        property_container filtered = property_map;

        if((filtered.contains(U"rect") && holds_alternative<rectangle_t>(filtered.get_value(U"rect"))) && (filtered.get_property<rectangle_t>(U"rect") == get_rect()))
        {
            filtered.remove(U"rect");
        }

        text_control::set_property_container(filtered, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, name, getter, setter);
            });
        });
    }
}