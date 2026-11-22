#include "label.h"
#include "text_layout.h"
#include "common/grapheme_map.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    label::label(const u32string &name) : text_control(name, U"label")
    {
        set_background_color(0u);
    }

    const u32string &label::get_text() const
    {
        return text;
    }

    void label::set_text(const u32string &value)
    {
        auto retained_owner = get_retained_owner();

        if(text == value)
        {
            return;
        }

        auto previous = text;
        text = value;
        notify_property_changed(U"text", previous, text, &on_text_changed);
    }

    bool label::get_multiline() const
    {
        return multiline;
    }

    void label::set_multiline(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(multiline == value)
        {
            return;
        }

        multiline = value;
        notify_property_changed(U"multiline", true, &on_multiline_changed);
    }

    horizontal_alignment_t label::get_horizontal_alignment() const
    {
        return horizontal_alignment;
    }

    void label::set_horizontal_alignment(horizontal_alignment_t value)
    {
        auto retained_owner = get_retained_owner();

        if(horizontal_alignment == value)
        {
            return;
        }

        horizontal_alignment = value;
        notify_property_changed(U"horizontal_alignment", true, &on_horizontal_alignment_changed);
    }

    vertical_alignment_t label::get_vertical_alignment() const
    {
        return vertical_alignment;
    }

    void label::set_vertical_alignment(vertical_alignment_t value)
    {
        auto retained_owner = get_retained_owner();

        if(vertical_alignment == value)
        {
            return;
        }

        vertical_alignment = value;
        notify_property_changed(U"vertical_alignment", true, &on_vertical_alignment_changed);
    }

    void label::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        auto inside = context.get_inset_rectangle(*this, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
        uint32_t foreground = get_foreground_color();

        if(!get_enabled())
        {
            foreground = render_style::get_disabled_color(foreground);
        }

        if((inside.width <= 0.0) || (inside.height <= 0.0))
        {
            return;
        }

        bool wrap = get_multiline();
        const auto &source = get_text();
        const auto &face = get_font();
        auto alignment = get_horizontal_alignment();
        double height = std::max(1.0, static_cast<double>(face.size) * render_style::TEXTBOX_LINE_HEIGHT_RATIO);

        if((!wrap && (alignment == horizontal_alignment_t::left)) && (source.find_first_of(U"\r\n") == u32string::npos))
        {
            double top = inside.top + get_text_alignment_offset(inside.height - height, get_vertical_alignment());
            context.push_clip(inside);
            context.draw_text(source, face, render_rectangle_t{inside.left, top, inside.width, height}, foreground);
            context.pop_clip();
            return;
        }

        u32string normalized_text;
        normalized_text.reserve(source.size());

        for(size_t index = 0u;index < source.size();index++)
        {
            char32_t value = source[index];

            if(value == U'\r')
            {
                if(((index + size_t{1u}) < source.size()) && (source[index + size_t{1u}] == U'\n'))
                {
                    continue;
                }

                value = U'\n';
            }

            if(wrap || (value != U'\n'))
            {
                normalized_text.push_back(value);
            }
        }

        auto measure = [&](const u32string &line)
        {
            return context.measure(line, face);
        };

        std::vector<text_line_t> line_list;
        std::vector<uint64_t> boundary_list;

        if(wrap)
        {
            grapheme_map map(normalized_text);
            boundary_list = map.get_boundary_list();
        }

        build_text_line_list(normalized_text, wrap, wrap ? std::optional<double>{inside.width} : std::nullopt, boundary_list, measure, line_list);
        double top = inside.top + get_text_alignment_offset(inside.height - (height * static_cast<double>(line_list.size())), get_vertical_alignment());
        context.push_clip(inside);

        for(const auto &line : line_list)
        {
            if(top >= (inside.top + inside.height))
            {
                break;
            }

            double offset = get_text_alignment_offset(inside.width - line.width, alignment);
            double width = std::max(inside.width - offset, line.width + render_style::TEXTBOX_TEXT_TRAILING_PADDING);
            context.draw_text(normalized_text.substr(line.start, line.end - line.start), face, render_rectangle_t{inside.left + offset, top, width, height}, foreground);
            top += height;
        }

        context.pop_clip();
    }
}