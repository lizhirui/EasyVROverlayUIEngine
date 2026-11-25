#include "combobox.h"
#include "easyvrui/common/require.h"
#include "text_editor.h"
#include "core/ui_runtime.h"
#include "scrollpanel.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    combobox::combobox(const u32string &name) : item_control(name, U"combobox"), editor(make_unique<text_editor>(*this, [this]() -> const u32string &
    {
        return text;
    },

    [this](const u32string &value)
    {
        set_text(value);
    },
    render_style::COMBOBOX_BUTTON_WIDTH - render_style::TEXT_HORIZONTAL_PADDING)),

    on_text_input(editor->on_text_input)
    {
        initialize_text_editor(*editor);
    }

    combobox::~combobox() = default;

    text_editor *combobox::get_editor()
    {
        return is_editable() ? editor.get() : nullptr;
    }

    const text_editor *combobox::get_editor() const
    {
        return is_editable() ? editor.get() : nullptr;
    }

    const u32string &combobox::get_text() const
    {
        return text;
    }

    void combobox::set_text(const u32string &value)
    {
        auto retained_owner = get_retained_owner();
        u32string normalized = is_editable() ? editor->normalize_text(value) : value;
        const auto &value_list = get_item_list().get_item_list();
        auto found = ranges::find(value_list, normalized);

        if(!is_editable() && !normalized.empty())
        {
            REQUIRE(found != value_list.end(), error_key_t::combobox_item_required);
        }

        auto previous_text = text;
        int64_t previous_index = selected_index;
        auto previous_item = get_selected_item();
        text = normalized;
        selected_index = (found == value_list.end()) ? int64_t{-1} : static_cast<int64_t>(distance(value_list.begin(), found));
        editor->clamp_selection();
        notify_selection_changed(previous_index, previous_item, selected_index, get_selected_item());
        notify_property_changed(U"text", previous_text, normalized, &on_text_changed);
    }

    bool combobox::is_editable() const
    {
        return dropdown_style == combobox_dropdown_style_t::dropdown;
    }

    combobox_dropdown_style_t combobox::get_dropdown_style() const
    {
        return dropdown_style;
    }

    void combobox::set_dropdown_style(combobox_dropdown_style_t value)
    {
        REQUIRE((value == combobox_dropdown_style_t::dropdown) || (value == combobox_dropdown_style_t::dropdown_list), error_key_t::property_type_mismatch, "dropdown_style");
        auto retained_owner = get_retained_owner();
        auto previous = dropdown_style;
        auto previous_text = text;
        dropdown_style = value;

        if(!is_editable() && (selected_index < 0))
        {
            text.clear();
        }

        auto next_text = text;
        editor->clamp_selection();
        notify_property_changed(U"dropdown_style", static_cast<int32_t>(previous), static_cast<int32_t>(value), &on_dropdown_style_changed);
        notify_property_changed(U"text", previous_text, next_text, &on_text_changed);
    }

    uint64_t combobox::get_visible_item_count() const
    {
        if(get_owning_window())
        {
            uint64_t height = get_runtime().get_popup_rectangle(*this).height;
            return max(uint64_t{1u}, height / get_row_height());
        }

        return render_style::POPUP_MAXIMUM_VISIBLE_ITEM_COUNT;
    }

    void combobox::open_dropdown()
    {
        if((expanded || get_item_list().get_item_list().empty()) || !get_runtime().is_interactable(*this))
        {
            return;
        }

        expanded = true;
        refresh_layout();

        if(selected_index >= 0)
        {
            reveal_item(static_cast<uint64_t>(selected_index));
        }

        get_runtime().notify_changed(*this);
    }

    void combobox::close_dropdown()
    {
        if(!expanded)
        {
            return;
        }

        expanded = false;
        get_runtime().notify_changed(*this);
    }

    bool combobox::get_dropped_down() const
    {
        return get_runtime().is_expanded(*this);
    }

    uint64_t combobox::get_dropdown_width() const
    {
        return 0u;
    }

    void combobox::accept_dropdown_item(int64_t index)
    {
        set_selected_index(index);
        set_dropped_down(false);
    }

    void combobox::set_dropped_down(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(value)
        {
            open_dropdown();
        }
        else
        {
            close_dropdown();
        }
    }

    void combobox::handle_item_list_changed(const vector<u32string> &previous)
    {
        auto retained_owner = get_retained_owner();
        int64_t previous_index = selected_index;
        u32string previous_item = ((previous_index >= 0) && (static_cast<size_t>(previous_index) < previous.size())) ? previous[static_cast<size_t>(previous_index)] : u32string{};
        uint64_t previous_scroll = scroll_offset;
        auto previous_text = text;
        refresh_item_list();
        auto next_text = text;
        notify_item_list_changed(previous, previous_index, previous_item, previous_scroll);
        notify_property_changed(U"text", previous_text, next_text, &on_text_changed);
    }

    void combobox::set_selected_index(int64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((value >= -1) && (value < static_cast<int64_t>(get_item_list().get_size())), error_key_t::selected_item_index_out_of_range);
        int64_t previous_index = selected_index;
        auto previous_item = get_selected_item();
        auto previous_text = text;
        selected_index = value;
        text = (value < 0) ? u32string{} : get_item_list().get_item(static_cast<size_t>(value));
        auto next_text = text;
        editor->clamp_selection();
        uint64_t position = static_cast<uint64_t>(text.size());
        editor->set_selection(position, position);

        if(value >= 0)
        {
            reveal_item(static_cast<uint64_t>(value));
        }

        notify_selection_changed(previous_index, previous_item, selected_index, get_selected_item());
        notify_property_changed(U"text", previous_text, next_text, &on_text_changed);
    }

    void combobox::process_input(control_input_event_args_t &event)
    {
        item_control::process_input(event);
        bool pressed = dropdown_button_pressed;

        if((event.type == control_input_type_t::pointer_down) && (event.has_local_position && event.has_local_position))
        {
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
            double left = event.x;
            double top = event.y;
            pressed = ((get_enabled() && get_visible()) && ((left >= max(0.0, rectangle.width - render_style::COMBOBOX_BUTTON_WIDTH)) && (left < rectangle.width))) && ((top >= 0.0) && (top < rectangle.height));
        }
        else if((event.type == control_input_type_t::pointer_up) || (event.type == control_input_type_t::focus_out))
        {
            pressed = false;
        }

        if(pressed != dropdown_button_pressed)
        {
            dropdown_button_pressed = pressed;
            invalidate();
        }
    }

    void combobox::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());
        render_rectangle_t button_rectangle{(rectangle.left + rectangle.width) - min(rectangle.width, render_style::COMBOBOX_BUTTON_WIDTH), rectangle.top, min(rectangle.width, render_style::COMBOBOX_BUTTON_WIDTH), rectangle.height};
        render_rectangle_t text_rectangle{rectangle.left, rectangle.top, max(0.0, rectangle.width - button_rectangle.width), rectangle.height};
        bool hover = get_enabled() && context.is_hovered(*this, button_rectangle);

        if(get_enabled() && context.is_hovered(*this, text_rectangle))
        {
            context.fill(text_rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        if(get_enabled() && dropdown_button_pressed)
        {
            context.fill(button_rectangle, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
        }
        else if(hover)
        {
            context.fill(button_rectangle, render_style::HOVER_OVERLAY_COLOR);
        }

        uint32_t foreground = get_foreground_color();

        if(!get_enabled())
        {
            foreground = render_style::get_disabled_color(foreground);
        }

        int64_t selected = get_selected_index();
        const auto &value_list = get_item_list().get_item_list();
        const u32string &value = ((selected >= 0) && (selected < static_cast<int64_t>(value_list.size()))) ? value_list[static_cast<size_t>(selected)] : get_text();
        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, is_editable() ? (editor->get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING) : render_style::COMBOBOX_BUTTON_WIDTH);

        if(is_editable())
        {
            editor->render_text(context, inside, foreground);
        }
        else
        {
            context.push_clip(inside);
            context.draw_text(value, get_font(), inside, foreground);
            context.pop_clip();
        }

        double center_x = button_rectangle.left + (button_rectangle.width * 0.5);
        double center_y = rectangle.top + (rectangle.height * 0.5);
        double horizontal_radius = min(render_style::COMBOBOX_ARROW_HORIZONTAL_RADIUS, button_rectangle.width * 0.5);
        double vertical_radius = min(render_style::COMBOBOX_ARROW_VERTICAL_RADIUS, button_rectangle.height * 0.5);
        context.draw_line(center_x - horizontal_radius, center_y - vertical_radius, center_x, center_y + vertical_radius, foreground, render_style::COMBOBOX_ARROW_THICKNESS);
        context.draw_line(center_x, center_y + vertical_radius, center_x + horizontal_radius, center_y - vertical_radius, foreground, render_style::COMBOBOX_ARROW_THICKNESS);
        bool focus = context.is_focused(*this);
        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);

        if(focus)
        {
            context.outline(text_rectangle, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
        }

        context.outline(button_rectangle, hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR);
        context.pop_clip();
    }

    uint32_t combobox::get_popup_background_color() const
    {
        const uint32_t COLOR = get_background_color();
        return (COLOR == render_style::CONTROL_BACKGROUND_COLOR) ? render_style::INPUT_BACKGROUND_COLOR : COLOR;
    }

    void combobox::render_overlay(render_context &context) const
    {
        if(expanded)
        {
            auto rectangle = context.get_popup_rectangle(*this);
            context.fill(rectangle, get_popup_background_color());
            context.push_clip(rectangle);
            double row = static_cast<double>(get_row_height());
            const auto &value_list = get_item_list().get_item_list();
            size_t offset = static_cast<size_t>(min(get_scroll_offset(), static_cast<uint64_t>(value_list.size())));
            int64_t hover = context.get_hovered_item(*this);

            for(size_t index = offset;index < value_list.size();index++)
            {
                double top_offset = static_cast<double>(index - offset) * row;

                if(top_offset >= rectangle.height)
                {
                    break;
                }

                render_rectangle_t item_rectangle{rectangle.left, rectangle.top + top_offset, rectangle.width, row};

                if((hover >= 0) && (index == static_cast<size_t>(hover)))
                {
                    context.fill(item_rectangle, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
                }

                auto text_rectangle = context.get_inset_rectangle(item_rectangle, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
                context.draw_text(value_list[index], get_font(), text_rectangle, get_foreground_color());
            }

            context.pop_clip();
            context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
        }
    }

    void combobox::refresh_item_list()
    {
        item_control::refresh_item_list();

        if(selected_index >= 0)
        {
            text = get_item_list().get_item(static_cast<size_t>(selected_index));
        }
        else if(!is_editable())
        {
            text.clear();
        }

        editor->clamp_selection();
    }
}