#include "desktop_app_tile.h"
#include <easyvrui.h>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

using namespace std;
using namespace easyvrui;

desktop_app_tile::desktop_app_tile(const u32string &name, bool removable) : button(name), user_application(removable)
{
}

void desktop_app_tile::set_icon_source(shared_ptr<const drawing_image> value)
{
    icon_source = move(value);
    invalidate();
}

void desktop_app_tile::set_icon_color(uint32_t value)
{
    icon_color = value;
    invalidate();
}

void desktop_app_tile::set_removal_mode(bool value)
{
    if(removal_mode != value)
    {
        removal_mode = value;
        invalidate();
    }
}

void desktop_app_tile::set_administrator_badge(bool value)
{
    administrator_badge = value;
    invalidate();
}

void desktop_app_tile::render(render_context &context) const
{
    auto rectangle = context.get_rectangle(*this);
    context.fill_rounded_rectangle(rectangle, CORNER_RADIUS, CORNER_RADIUS, get_background_color());
    bool interactive = get_enabled() && (!removal_mode || user_application);
    bool hovered = interactive && context.is_hovered(*this);

    if(hovered)
    {
        context.fill_rounded_rectangle(rectangle, CORNER_RADIUS, CORNER_RADIUS, render_style::HOVER_OVERLAY_COLOR);
    }

    context.push_clip(rectangle);
    render_rectangle_t icon_rectangle{rectangle.left + ((rectangle.width - ICON_EDGE) * 0.5), rectangle.top + ICON_TOP_PADDING, ICON_EDGE, ICON_EDGE};

    if(icon_source)
    {
        double source_width = static_cast<double>(icon_source->get_width());
        double source_height = static_cast<double>(icon_source->get_height());
        double scale = min(ICON_EDGE / source_width, ICON_EDGE / source_height);
        render_rectangle_t target{icon_rectangle.left + ((ICON_EDGE - (source_width * scale)) * 0.5), icon_rectangle.top + ((ICON_EDGE - (source_height * scale)) * 0.5), source_width * scale, source_height * scale};
        context.draw_image(*icon_source, target);
    }
    else
    {
        context.fill_rounded_rectangle(icon_rectangle, CORNER_RADIUS, CORNER_RADIUS, icon_color);
        context.draw_text(get_text().substr(0u, 1u), icon_font, icon_rectangle, FALLBACK_TEXT_COLOR, true);
    }

    if(administrator_badge)
    {
        static constexpr double BADGE_EDGE = 24.0;
        auto badge = drawing_image::get_administrator_shield();

        if(badge)
        {
            context.draw_image(*badge, {icon_rectangle.left + (icon_rectangle.width - BADGE_EDGE), icon_rectangle.top + (icon_rectangle.height - BADGE_EDGE), BADGE_EDGE, BADGE_EDGE});
        }
    }

    render_rectangle_t caption_rectangle{rectangle.left + CAPTION_HORIZONTAL_PADDING, rectangle.top + CAPTION_TOP, rectangle.width - (CAPTION_HORIZONTAL_PADDING * 2.0), CAPTION_HEIGHT};
    uint32_t foreground = interactive ? get_foreground_color() : render_style::get_disabled_color(get_foreground_color());
    const auto &tile_font = get_font();
    const auto &caption = get_text();

    auto fit_text = [&context, &tile_font, &caption_rectangle](const u32string &value)
    {
        static constexpr char32_t ELLIPSIS[] = U"\u2026";
        size_t lower = 0u;
        size_t upper = value.size();

        while((upper - lower) > 1u)
        {
            size_t middle = lower + ((upper - lower) / 2u);
            auto result = value.substr(0u, middle) + ELLIPSIS;

            if(context.measure(result, tile_font) <= caption_rectangle.width)
            {
                lower = middle;
            }
            else
            {
                upper = middle;
            }
        }

        return value.substr(0u, lower) + ELLIPSIS;
    };

    if(context.measure(caption, tile_font) <= caption_rectangle.width)
    {
        context.draw_text(caption, tile_font, caption_rectangle, foreground, true);
    }
    else
    {
        auto separator = caption.find(U' ');
        bool drawn = false;

        if((separator != u32string::npos) && (separator > 0u))
        {
            u32string first_line = caption.substr(0u, separator);
            u32string second_line = caption.substr(separator + 1u);

            if(!second_line.empty() && ((context.measure(first_line, tile_font) <= caption_rectangle.width) && (context.measure(second_line, tile_font) <= caption_rectangle.width)))
            {
                double line_height = caption_rectangle.height * 0.5;
                context.draw_text(first_line, tile_font, render_rectangle_t{caption_rectangle.left, caption_rectangle.top, caption_rectangle.width, line_height}, foreground, true);
                context.draw_text(second_line, tile_font, render_rectangle_t{caption_rectangle.left, caption_rectangle.top + line_height, caption_rectangle.width, line_height}, foreground, true);
                drawn = true;
            }
        }

        if(!drawn)
        {
            context.draw_text(fit_text(caption), tile_font, caption_rectangle, foreground, false);
        }
    }

    if(removal_mode && user_application)
    {
        double x = (rectangle.left + rectangle.width) - REMOVE_BADGE_INSET;
        double y = rectangle.top + REMOVE_BADGE_INSET;
        context.fill_ellipse(x, y, REMOVE_BADGE_RADIUS, REMOVE_BADGE_RADIUS, REMOVE_BADGE_COLOR);
        context.draw_line(x - REMOVE_MARK_EXTENT, y - REMOVE_MARK_EXTENT, x + REMOVE_MARK_EXTENT, y + REMOVE_MARK_EXTENT, FALLBACK_TEXT_COLOR, REMOVE_MARK_THICKNESS);
        context.draw_line(x - REMOVE_MARK_EXTENT, y + REMOVE_MARK_EXTENT, x + REMOVE_MARK_EXTENT, y - REMOVE_MARK_EXTENT, FALLBACK_TEXT_COLOR, REMOVE_MARK_THICKNESS);
    }

    context.pop_clip();
    bool focused = interactive && context.is_focused(*this);
    uint32_t outline = focused ? render_style::FOCUSED_OUTLINE_COLOR : (hovered ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR);
    context.outline_rounded_rectangle(rectangle, CORNER_RADIUS, CORNER_RADIUS, outline, focused ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
}