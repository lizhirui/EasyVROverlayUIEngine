#include "textbox.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace easyvr
{
    using namespace std;

    textbox::textbox(const u32string &name) : text_control(name, U"textbox"), editor(*this, [this]() -> const u32string &
    {
        return text;
    },

    [this](const u32string &value)
    {
        set_text(value);
    }),

    on_text_input(editor.on_text_input), on_composition_changed(editor.on_composition_changed)
    {
        initialize_text_editor(editor);
    }

    text_editor *textbox::get_editor()
    {
        return editor.get_selectable() ? &editor : nullptr;
    }

    const text_editor *textbox::get_editor() const
    {
        return editor.get_selectable() ? &editor : nullptr;
    }

    bool textbox::is_focusable() const
    {
        return true;
    }

    const u32string &textbox::get_text() const
    {
        return text;
    }

    void textbox::set_text(const u32string &value)
    {
        auto change = get_change_guard();
        u32string normalized = editor.normalize_text(value);

        if(text == normalized)
        {
            return;
        }

        text = normalized;
        editor.clamp_selection();
    }

    bool textbox::get_read_only() const
    {
        return editor.get_read_only();
    }

    void textbox::set_read_only(bool value)
    {
        editor.set_read_only(value);
    }

    bool textbox::get_selectable() const
    {
        return editor.get_selectable();
    }

    void textbox::set_selectable(bool value)
    {
        editor.set_selectable(value);
    }

    bool textbox::get_multiline() const
    {
        return editor.get_multiline();
    }

    void textbox::set_multiline(bool value)
    {
        editor.set_multiline(value);
    }

    bool textbox::get_horizontal_scrollbar_visible() const
    {
        return editor.get_horizontal_scrollbar_visible();
    }

    void textbox::set_horizontal_scrollbar_visible(bool value)
    {
        editor.set_horizontal_scrollbar_visible(value);
    }

    bool textbox::get_vertical_scrollbar_visible() const
    {
        return editor.get_vertical_scrollbar_visible();
    }

    void textbox::set_vertical_scrollbar_visible(bool value)
    {
        editor.set_vertical_scrollbar_visible(value);
    }

    uint64_t textbox::get_selection_start() const
    {
        return editor.get_selection_start();
    }

    uint64_t textbox::get_selection_length() const
    {
        return editor.get_selection_length();
    }

    uint64_t textbox::get_selection_anchor() const
    {
        return editor.get_selection_anchor();
    }

    uint64_t textbox::get_selection_active() const
    {
        return editor.get_selection_active();
    }

    void textbox::set_selection(uint64_t anchor, uint64_t active)
    {
        editor.set_selection(anchor, active);
    }

    void textbox::set_selection_start(uint64_t value)
    {
        editor.set_selection_start(value);
    }

    void textbox::set_selection_length(uint64_t value)
    {
        editor.set_selection_length(value);
    }

    u32string textbox::get_selected_text() const
    {
        return editor.get_selected_text();
    }

    void textbox::replace_selected_text(const u32string &value)
    {
        editor.replace_selected_text(value);
    }

    uint64_t textbox::get_max_length() const
    {
        return editor.get_max_length();
    }

    void textbox::set_max_length(uint64_t value)
    {
        editor.set_max_length(value);
    }

    void textbox::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());
        bool hover = get_enabled() && context.is_hovered(*this);

        if(hover)
        {
            context.fill(rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        uint32_t foreground = get_foreground_color();

        if(!get_enabled())
        {
            foreground = render_style::get_disabled_color(foreground);
        }

        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, editor.get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING);
        editor.render_text(context, inside, foreground);
        bool focus = context.is_focused(*this);
        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }

    void textbox::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void textbox::set_property_container(const property_container &property_map, property_error_list_t *error_list)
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

    void textbox::process_property_change(event_data_t &event)
    {
        text_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"max_length")
        {
            on_max_length_changed.call(*this, event);
        }

        if(key == U"text")
        {
            on_text_changed.call(*this, event);
        }

        if(key == U"read_only")
        {
            on_read_only_changed.call(*this, event);
        }

        if(key == U"selectable")
        {
            on_selectable_changed.call(*this, event);
        }

        if(key == U"multiline")
        {
            on_multiline_changed.call(*this, event);
        }

        if(key == U"horizontal_scrollbar_visible")
        {
            on_horizontal_scrollbar_visible_changed.call(*this, event);
        }

        if(key == U"vertical_scrollbar_visible")
        {
            on_vertical_scrollbar_visible_changed.call(*this, event);
        }
    }

    void textbox::select(uint64_t start, uint64_t length)
    {
        editor.select(start, length);
    }

    void textbox::replace_selection(const u32string &value)
    {
        editor.replace_selection(value);
    }

    const u32string &textbox::get_composition() const
    {
        return editor.get_composition();
    }

    void textbox::set_composition(const u32string &value, const vector<u32string> &candidate_list, uint64_t candidate_index)
    {
        editor.set_composition(value, candidate_list, candidate_index);
    }

    void textbox::process_change_completed(const property_container &previous, const property_container &current)
    {
        text_control::process_change_completed(previous, current);

        if((previous.get_value(U"selection_anchor") == current.get_value(U"selection_anchor")) && (previous.get_value(U"selection_active") == current.get_value(U"selection_active")))
        {
            return;
        }

        event_data_t event{*this, {}, U"selection_changed"};
        event.data.insert(U"start", current.get_value(U"selection_start"));
        event.data.insert(U"length", current.get_value(U"selection_length"));
        on_selection_changed.call(*this, event);
    }

    void textbox::render_overlay(render_context &context) const
    {
        editor.render_candidate_list(context);
    }
}