#include "combobox.h"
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
        uint64_t position = static_cast<uint64_t>(text.size());
        editor.set_selection(position, position);
    }

    void combobox::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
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

        double center_x = (rectangle.left + rectangle.width) - render_style::COMBOBOX_ARROW_CENTER_OFFSET;
        double center_y = rectangle.top + (rectangle.height * 0.5);
        context.draw_line(center_x - render_style::COMBOBOX_ARROW_HORIZONTAL_RADIUS, center_y - render_style::COMBOBOX_ARROW_VERTICAL_RADIUS, center_x, center_y + render_style::COMBOBOX_ARROW_VERTICAL_RADIUS, foreground, render_style::COMBOBOX_ARROW_THICKNESS);
        context.draw_line(center_x, center_y + render_style::COMBOBOX_ARROW_VERTICAL_RADIUS, center_x + render_style::COMBOBOX_ARROW_HORIZONTAL_RADIUS, center_y - render_style::COMBOBOX_ARROW_VERTICAL_RADIUS, foreground, render_style::COMBOBOX_ARROW_THICKNESS);
        bool focus = context.is_focused(*this);
        context.outline(rectangle, focus ? render_style::FOCUSED_OUTLINE_COLOR : (hover ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR), focus ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
    }

    void combobox::render_overlay(render_context &context) const
    {
        if(expanded)
        {
            render_item_list(context, context.get_popup_rectangle(*this));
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