#include "textbox.h"
#include "text_editor.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace easyvrui
{
    using namespace std;

    textbox::textbox(const u32string &name) : text_control(name, U"textbox"), editor(make_unique<text_editor>(*this, [this]() -> const u32string &
    {
        return text;
    },

    [this](const u32string &value)
    {
        set_text(value);
    })),

    on_text_input(editor->on_text_input)
    {
        set_background_color(render_style::INPUT_BACKGROUND_COLOR);
        editor->align_text = true;
        initialize_text_editor(*editor);

        editor->on_selection_changed += [this](control_base &, event_args_t &event)
        {
            on_selection_changed.call(*this, event);
        };
    }

    textbox::~textbox() = default;

    text_editor *textbox::get_editor()
    {
        return editor->get_selectable() ? editor.get() : nullptr;
    }

    const text_editor *textbox::get_editor() const
    {
        return editor->get_selectable() ? editor.get() : nullptr;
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
        auto retained_owner = get_retained_owner();
        u32string normalized = editor->normalize_text(value);

        if(text == normalized)
        {
            return;
        }

        auto previous = text;
        text = normalized;
        editor->clamp_selection();
        notify_property_changed(U"text", previous, text, &on_text_changed);
    }

    bool textbox::get_read_only() const
    {
        return editor->get_read_only();
    }

    void textbox::set_read_only(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->get_read_only() == value)
        {
            return;
        }

        auto previous = editor->get_read_only();
        editor->set_read_only(value);
        notify_property_changed(U"read_only", previous, editor->get_read_only(), &on_read_only_changed);
    }

    bool textbox::get_selectable() const
    {
        return editor->get_selectable();
    }

    void textbox::set_selectable(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->get_selectable() == value)
        {
            return;
        }

        auto previous = editor->get_selectable();
        editor->set_selectable(value);
        notify_property_changed(U"selectable", previous, editor->get_selectable(), &on_selectable_changed);
    }

    bool textbox::get_multiline() const
    {
        return editor->get_multiline();
    }

    void textbox::set_multiline(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->get_multiline() == value)
        {
            return;
        }

        auto previous = editor->get_multiline();
        editor->set_multiline(value);
        notify_property_changed(U"multiline", previous, editor->get_multiline(), &on_multiline_changed);
    }

    bool textbox::get_horizontal_scrollbar_visible() const
    {
        return editor->get_horizontal_scrollbar_visible();
    }

    void textbox::set_horizontal_scrollbar_visible(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->get_horizontal_scrollbar_visible() == value)
        {
            return;
        }

        auto previous = editor->get_horizontal_scrollbar_visible();
        editor->set_horizontal_scrollbar_visible(value);
        notify_property_changed(U"horizontal_scrollbar_visible", previous, editor->get_horizontal_scrollbar_visible(), &on_horizontal_scrollbar_visible_changed);
    }

    bool textbox::get_vertical_scrollbar_visible() const
    {
        return editor->get_vertical_scrollbar_visible();
    }

    void textbox::set_vertical_scrollbar_visible(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->get_vertical_scrollbar_visible() == value)
        {
            return;
        }

        auto previous = editor->get_vertical_scrollbar_visible();
        editor->set_vertical_scrollbar_visible(value);
        notify_property_changed(U"vertical_scrollbar_visible", previous, editor->get_vertical_scrollbar_visible(), &on_vertical_scrollbar_visible_changed);
    }

    uint64_t textbox::get_selection_start() const
    {
        return editor->get_selection_start();
    }

    uint64_t textbox::get_selection_length() const
    {
        return editor->get_selection_length();
    }

    uint64_t textbox::get_selection_anchor() const
    {
        return editor->get_selection_anchor();
    }

    uint64_t textbox::get_selection_active() const
    {
        return editor->get_selection_active();
    }

    void textbox::set_selection(uint64_t anchor, uint64_t active)
    {
        editor->set_selection(anchor, active);
    }

    void textbox::set_selection_start(uint64_t value)
    {
        editor->set_selection_start(value);
    }

    void textbox::set_selection_length(uint64_t value)
    {
        editor->set_selection_length(value);
    }

    u32string textbox::get_selected_text() const
    {
        return editor->get_selected_text();
    }

    void textbox::set_selected_text(const u32string &value)
    {
        editor->set_selected_text(value);
    }

    bool textbox::get_can_undo() const
    {
        return (editor != nullptr) && editor->get_can_undo();
    }

    bool textbox::get_can_redo() const
    {
        return (editor != nullptr) && editor->get_can_redo();
    }

    bool textbox::undo()
    {
        return editor->undo();
    }

    bool textbox::redo()
    {
        return editor->redo();
    }

    uint64_t textbox::get_max_length() const
    {
        return editor->get_max_length();
    }

    void textbox::set_max_length(uint64_t value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->get_max_length() == value)
        {
            return;
        }

        auto previous = editor->get_max_length();
        editor->set_max_length(value);
        notify_property_changed(U"max_length", previous, editor->get_max_length(), &on_max_length_changed);
    }

    horizontal_alignment_t textbox::get_horizontal_alignment() const
    {
        return editor->horizontal_alignment;
    }

    void textbox::set_horizontal_alignment(horizontal_alignment_t value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->horizontal_alignment == value)
        {
            return;
        }

        editor->horizontal_alignment = value;
        editor->caret_visibility_pending = true;
        editor->vertical_navigation_active = false;
        notify_property_changed(U"horizontal_alignment", true, &on_horizontal_alignment_changed);
    }

    vertical_alignment_t textbox::get_vertical_alignment() const
    {
        return editor->vertical_alignment;
    }

    void textbox::set_vertical_alignment(vertical_alignment_t value)
    {
        auto retained_owner = get_retained_owner();

        if(editor->vertical_alignment == value)
        {
            return;
        }

        editor->vertical_alignment = value;
        editor->caret_visibility_pending = true;
        editor->vertical_navigation_active = false;
        notify_property_changed(U"vertical_alignment", true, &on_vertical_alignment_changed);
    }

    rectangle_t textbox::get_input_rectangle() const
    {
        return editor->get_input_rectangle();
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

        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, editor->get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING);
        editor->render_text(context, inside, foreground);
        bool focus = context.is_focused(*this);
        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
        context.pop_clip();
    }

    void textbox::select(uint64_t start, uint64_t length)
    {
        editor->select(start, length);
    }
}