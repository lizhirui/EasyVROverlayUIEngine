#include "combobox.h"
#include "core/ui_runtime.h"
#include "scrollpanel.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    combobox::combobox(const u32string &name) : item_control(name, U"combobox"), editor(*this, [this]() -> const u32string &
    {
        return text;
    },

    [this](const u32string &value)
    {
        set_text(value);
    },
    render_style::COMBOBOX_BUTTON_WIDTH - render_style::TEXT_HORIZONTAL_PADDING),

    on_text_input(editor.on_text_input), on_composition_changed(editor.on_composition_changed)
    {
        initialize_text_editor(editor);
    }

    text_editor *combobox::get_editor()
    {
        return editable ? &editor : nullptr;
    }

    const text_editor *combobox::get_editor() const
    {
        return editable ? &editor : nullptr;
    }

    const u32string &combobox::get_text() const
    {
        return text;
    }

    void combobox::set_text(const u32string &value)
    {
        auto change = get_change_guard();
        u32string normalized = editable ? editor.normalize_text(value) : value;
        const auto &value_list = item_list.get_item_list();
        auto found = ranges::find(value_list, normalized);

        if(!editable && !normalized.empty())
        {
            REQUIRE(found != value_list.end(), error_key_t::combobox_item_required);
        }

        text = normalized;
        selected_index = (found == value_list.end()) ? int64_t{-1} : static_cast<int64_t>(distance(value_list.begin(), found));
        editor.clamp_selection();
    }

    bool combobox::get_editable() const
    {
        return editable;
    }

    void combobox::set_editable(bool value)
    {
        auto change = get_change_guard();
        editable = value;

        if(!editable && (selected_index < 0))
        {
            text.clear();
        }

        if(!editable)
        {
            editor.set_composition(U"");
        }

        editor.clamp_selection();
    }

    void combobox::open_dropdown()
    {
        if((expanded || item_list.get_item_list().empty()) || !get_runtime().is_interactable(*this))
        {
            return;
        }

        expanded = true;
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

    bool combobox::get_is_dropdown_open() const
    {
        return get_runtime().is_expanded(*this);
    }

    void combobox::handle_item_list_changed()
    {
        auto change = get_change_guard();
        item_control::handle_item_list_changed();

        if(selected_index >= 0)
        {
            text = item_list.get_item(static_cast<size_t>(selected_index));
        }
        else if(!editable)
        {
            text.clear();
        }

        editor.clamp_selection();
    }

    void combobox::set_selected_index(int64_t value)
    {
        auto change = get_change_guard();
        item_control::set_selected_index(value);
        text = (value < 0) ? u32string{} : item_list.get_item(static_cast<size_t>(value));
        editor.set_composition(U"");
        editor.clamp_selection();
        uint64_t position = static_cast<uint64_t>(text.size());
        editor.set_selection(position, position);
    }

    void combobox::process_input(event_data_t &event)
    {
        item_control::process_input(event);
        bool pressed = dropdown_button_pressed;

        if((event.name == U"pointer_down") && (event.data.contains(U"x") && event.data.contains(U"y")))
        {
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
            double left = event.data.get_property<double>(U"x");
            double top = event.data.get_property<double>(U"y");
            pressed = ((get_enabled() && get_visible()) && ((left >= max(0.0, rectangle.width - render_style::COMBOBOX_BUTTON_WIDTH)) && (left < rectangle.width))) && ((top >= 0.0) && (top < rectangle.height));
        }
        else if((event.name == U"pointer_up") || (event.name == U"focus_out"))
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
        const auto &value_list = item_list.get_item_list();
        const u32string &value = ((selected >= 0) && (selected < static_cast<int64_t>(value_list.size()))) ? value_list[static_cast<size_t>(selected)] : get_text();
        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, editable ? (editor.get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING) : render_style::COMBOBOX_BUTTON_WIDTH);

        if(editable)
        {
            editor.render_text(context, inside, foreground);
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

    void combobox::render_overlay(render_context &context) const
    {
        if(expanded)
        {
            auto rectangle = context.get_popup_rectangle(*this);
            context.fill(rectangle, get_background_color());
            context.push_clip(rectangle);
            double row = static_cast<double>(get_row_height());
            const auto &value_list = item_list.get_item_list();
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

        if(editable)
        {
            editor.render_candidate_list(context);
        }
    }

    void combobox::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        item_control::get_property_container(result);
    }

    void combobox::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        item_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void combobox::process_property_change(event_data_t &event)
    {
        item_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"editable")
        {
            on_editable_changed.call(*this, event);
        }

        if(key == U"text")
        {
            on_text_changed.call(*this, event);
        }
    }
}