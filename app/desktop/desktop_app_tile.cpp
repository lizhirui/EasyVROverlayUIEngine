#include "desktop_app_tile.h"
#include "drawing_image.h"
#include "easyvr/render/render_context.h"
#include "easyvr/render/render_style.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

using namespace std;
using namespace easyvr;

desktop_app_tile::desktop_app_tile(const u32string &name) : button(name)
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

void desktop_app_tile::render(render_context &context) const
{
    auto rectangle = context.get_rectangle(*this);
    context.fill_rounded_rectangle(rectangle, CORNER_RADIUS, CORNER_RADIUS, get_background_color());
    bool hovered = get_enabled() && context.is_hovered(*this);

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

    render_rectangle_t caption_rectangle{rectangle.left + CAPTION_HORIZONTAL_PADDING, rectangle.top + CAPTION_TOP, rectangle.width - (CAPTION_HORIZONTAL_PADDING * 2.0), CAPTION_HEIGHT};
    uint32_t foreground = get_enabled() ? get_foreground_color() : render_style::get_disabled_color(get_foreground_color());
    const auto &tile_font = get_font();
    u32string caption = get_text();

    auto fit_text = [&context, &tile_font, &caption_rectangle](const u32string &value)
    {
        if(context.measure(value, tile_font) <= caption_rectangle.width)
        {
            return value;
        }

        static constexpr char32_t ELLIPSIS[] = U"\u2026";
        u32string result = value;

        while(!result.empty())
        {
            result.pop_back();

            if(context.measure(result + ELLIPSIS, tile_font) <= caption_rectangle.width)
            {
                return result + ELLIPSIS;
            }
        }

        return u32string(ELLIPSIS);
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

    context.pop_clip();
    bool focused = context.is_focused(*this);
    uint32_t outline = focused ? render_style::FOCUSED_OUTLINE_COLOR : (hovered ? render_style::HOVERED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR);
    context.outline_rounded_rectangle(rectangle, CORNER_RADIUS, CORNER_RADIUS, outline, focused ? render_style::FOCUSED_OUTLINE_THICKNESS : render_style::NORMAL_OUTLINE_THICKNESS);
}