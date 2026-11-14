#include "numericupdown.h"
#include "drawing_path.h"
#include "common/error.h"
#include "common/numeric_math.h"
#include "common/keyboard_key.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include "scrollpanel.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    numericupdown::numericupdown(const u32string &name) : text_control(name, U"numericupdown"), editor(*this, [this]() -> const u32string &
    {
        return edit_text;
    },

    [this](const u32string &next)
    {
        set_edit_text(next);
    },

    ARROW_WIDTH)
    {
        edit_text = format_value();
        initialize_text_editor(editor);
    }

    u32string numericupdown::format_value() const
    {
        ostringstream output;
        output.imbue(locale::classic());
        ((output << fixed) << setprecision(static_cast<int>(decimal_places))) << value;
        string narrow = output.str();
        return u32string(narrow.begin(), narrow.end());
    }

    void numericupdown::set_edit_text(const u32string &next)
    {
        auto is_allowed = [this](char32_t character)
        {
            return (((character >= U'0') && (character <= U'9')) || (character == U'-')) || ((decimal_places > 0u) && (character == U'.'));
        };

        size_t start = min(static_cast<size_t>(editor.get_selection_start()), edit_text.size());
        size_t length = min(static_cast<size_t>(editor.get_selection_length()), edit_text.size() - start);
        u32string_view before(edit_text.data(), start);
        u32string_view after((edit_text.data() + start) + length, (edit_text.size() - start) - length);
        u32string_view proposed(next);

        if((proposed.size() >= (before.size() + after.size())) && (proposed.starts_with(before) && proposed.ends_with(after)))
        {
            auto inserted = proposed.substr(before.size(), (proposed.size() - before.size()) - after.size());

            if(!inserted.empty() && none_of(inserted.begin(), inserted.end(), is_allowed))
            {
                return;
            }
        }

        u32string filtered;
        filtered.reserve(next.size());

        for(char32_t character : next)
        {
            if(is_allowed(character))
            {
                filtered.push_back(character);
            }
        }

        if(!next.empty() && filtered.empty())
        {
            return;
        }

        edit_text = filtered;
        invalidate();
        string narrow;
        narrow.reserve(edit_text.size());

        for(char32_t character : edit_text)
        {
            narrow.push_back(static_cast<char>(character));
        }

        double parsed = 0.0;
        auto [end, error] = from_chars(narrow.data(), narrow.data() + narrow.size(), parsed);

        if(((error == errc{}) && (end == (narrow.data() + narrow.size()))) && isfinite(parsed))
        {
            auto change = get_change_guard();
            value = clamp(parsed, minimum, maximum);
        }
    }

    void numericupdown::commit_edit()
    {
        edit_text = format_value();
        editor.clamp_selection();
        invalidate();
    }

    text_editor *numericupdown::get_editor()
    {
        return (get_focus_target_index() == FOCUS_TARGET_EDITOR) ? &editor : nullptr;
    }

    const text_editor *numericupdown::get_editor() const
    {
        return (get_focus_target_index() == FOCUS_TARGET_EDITOR) ? &editor : nullptr;
    }

    bool numericupdown::is_focusable() const
    {
        return true;
    }

    size_t numericupdown::get_focus_target_count() const
    {
        return FOCUS_TARGET_COUNT;
    }

    size_t numericupdown::get_focus_target_at(double left, double top) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);

        if(((left < rectangle.left) || (left >= (rectangle.left + rectangle.width))) || ((top < rectangle.top) || (top >= (rectangle.top + rectangle.height))))
        {
            return FOCUS_TARGET_EDITOR;
        }

        if(left < ((rectangle.left + rectangle.width) - ARROW_WIDTH))
        {
            return FOCUS_TARGET_EDITOR;
        }

        return (top < (rectangle.top + (rectangle.height * 0.5))) ? FOCUS_TARGET_UP : FOCUS_TARGET_DOWN;
    }

    double numericupdown::get_value() const
    {
        return value;
    }

    void numericupdown::set_value(double next)
    {
        REQUIRE(isfinite(next), error_key_t::finite_number_required);
        auto change = get_change_guard();
        value = clamp(next, minimum, maximum);
        edit_text = format_value();
        editor.clamp_selection();
        invalidate();
    }

    double numericupdown::get_minimum() const
    {
        return minimum;
    }

    void numericupdown::set_minimum(double next)
    {
        REQUIRE(isfinite(next), error_key_t::finite_number_required);
        REQUIRE(next < maximum, error_key_t::property_type_mismatch, "minimum");
        auto change = get_change_guard();
        minimum = next;
        value = clamp(value, minimum, maximum);
        edit_text = format_value();
        editor.clamp_selection();
        invalidate();
    }

    double numericupdown::get_maximum() const
    {
        return maximum;
    }

    void numericupdown::set_maximum(double next)
    {
        REQUIRE(isfinite(next), error_key_t::finite_number_required);
        REQUIRE(next > minimum, error_key_t::property_type_mismatch, "maximum");
        auto change = get_change_guard();
        maximum = next;
        value = clamp(value, minimum, maximum);
        edit_text = format_value();
        editor.clamp_selection();
        invalidate();
    }

    double numericupdown::get_step() const
    {
        return step;
    }

    void numericupdown::set_step(double next)
    {
        REQUIRE(isfinite(next) && (next > 0.0), error_key_t::finite_number_required);
        auto change = get_change_guard();
        step = next;
    }

    uint32_t numericupdown::get_decimal_places() const
    {
        return decimal_places;
    }

    void numericupdown::set_decimal_places(uint32_t next)
    {
        REQUIRE(next <= MAX_DECIMAL_PLACES, error_key_t::property_type_mismatch, "decimal_places");
        auto change = get_change_guard();
        decimal_places = next;
        edit_text = format_value();
        editor.clamp_selection();
        invalidate();
    }

    void numericupdown::process_input(event_data_t &event)
    {
        text_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            return;
        }

        if(event.name == U"focus_out")
        {
            commit_edit();
        }
        else if(((event.name == U"click") && event.data.contains(U"x")) && event.data.contains(U"y"))
        {
            double x = event.data.get_property<double>(U"x");
            double y = event.data.get_property<double>(U"y");
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);

            if((((x >= max(0.0, rectangle.width - ARROW_WIDTH)) && (x < rectangle.width)) && (y >= 0.0)) && (y < rectangle.height))
            {
                commit_edit();
                set_value(get_stepped_range_value(value, step, minimum, maximum, y < (rectangle.height * 0.5)));
            }
        }
        else if((event.name == U"key_down") && event.data.contains(U"key"))
        {
            auto key = parse_keyboard_key(event.data.get_property<u32string>(U"key"));

            if(((get_focus_target_index() != FOCUS_TARGET_EDITOR) && ((key == keyboard_key_t::enter) || (key == keyboard_key_t::space))) || ((get_focus_target_index() == FOCUS_TARGET_EDITOR) && ((key == keyboard_key_t::up) || (key == keyboard_key_t::down))))
            {
                commit_edit();
                set_value(get_stepped_range_value(value, step, minimum, maximum, (get_focus_target_index() == FOCUS_TARGET_UP) || (key == keyboard_key_t::up)));
            }
            else if(key == keyboard_key_t::enter)
            {
                commit_edit();
            }
        }
    }

    void numericupdown::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());
        double arrow_width = min(rectangle.width, ARROW_WIDTH);
        double arrow_left = (rectangle.left + rectangle.width) - arrow_width;
        double middle = rectangle.top + (rectangle.height * 0.5);
        render_rectangle_t body{rectangle.left, rectangle.top, rectangle.width - arrow_width, rectangle.height};
        render_rectangle_t upper{arrow_left, rectangle.top, arrow_width, middle - rectangle.top};
        render_rectangle_t lower{arrow_left, middle, arrow_width, (rectangle.top + rectangle.height) - middle};

        if(get_enabled())
        {
            for(const auto &part : {body, upper, lower})
            {
                if(context.is_hovered(*this, part))
                {
                    context.fill(part, render_style::HOVER_OVERLAY_COLOR);
                }
            }
        }

        uint32_t foreground = get_enabled() ? get_foreground_color() : render_style::get_disabled_color(get_foreground_color());
        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, ARROW_WIDTH + render_style::TEXT_HORIZONTAL_PADDING);
        editor.render_text(context, inside, foreground);
        context.draw_line(arrow_left, rectangle.top, arrow_left, rectangle.top + rectangle.height, render_style::NORMAL_OUTLINE_COLOR);
        context.draw_line(arrow_left, middle, arrow_left + arrow_width, middle, render_style::NORMAL_OUTLINE_COLOR);
        double center_x = arrow_left + (arrow_width * 0.5);
        double button_height = rectangle.height * 0.5;
        double upper_center_y = rectangle.top + (button_height * 0.5);
        double lower_center_y = upper_center_y + button_height;
        double half_arrow_height = min(ARROW_SIZE * 0.5, button_height * 0.5);
        double half_arrow_width = min(ARROW_SIZE, arrow_width * 0.5);
        drawing_path upper_arrow;
        upper_arrow.move_to(center_x, upper_center_y - half_arrow_height);
        upper_arrow.line_to(center_x + half_arrow_width, upper_center_y + half_arrow_height);
        upper_arrow.line_to(center_x - half_arrow_width, upper_center_y + half_arrow_height);
        upper_arrow.close();
        context.fill_path(upper_arrow, foreground);
        drawing_path lower_arrow;
        lower_arrow.move_to(center_x, lower_center_y + half_arrow_height);
        lower_arrow.line_to(center_x + half_arrow_width, lower_center_y - half_arrow_height);
        lower_arrow.line_to(center_x - half_arrow_width, lower_center_y - half_arrow_height);
        lower_arrow.close();
        context.fill_path(lower_arrow, foreground);
        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);

        if(context.is_focused(*this))
        {
            const auto &part = (get_focus_target_index() == FOCUS_TARGET_UP) ? upper : ((get_focus_target_index() == FOCUS_TARGET_DOWN) ? lower : body);
            context.outline(part, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
        }

        context.pop_clip();
    }

    void numericupdown::render_overlay(render_context &context) const
    {
        editor.render_candidate_list(context);
    }

    void numericupdown::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        text_control::get_property_container(result);
    }

    void numericupdown::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        text_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            double next_minimum = property_map.contains(U"minimum") ? property_map.get_property<double>(U"minimum") : minimum;
            double next_maximum = property_map.contains(U"maximum") ? property_map.get_property<double>(U"maximum") : maximum;

            if(property_map.contains(U"minimum") || property_map.contains(U"maximum"))
            {
                set_range_bound(*this, next_minimum, next_maximum);
            }
        });

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void numericupdown::process_property_change(event_data_t &event)
    {
        text_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"value")
        {
            on_value_changed.call(*this, event);
        }

        if(key == U"minimum")
        {
            on_minimum_changed.call(*this, event);
        }

        if(key == U"maximum")
        {
            on_maximum_changed.call(*this, event);
        }

        if(key == U"step")
        {
            on_step_changed.call(*this, event);
        }

        if(key == U"decimal_places")
        {
            on_decimal_places_changed.call(*this, event);
        }
    }
}