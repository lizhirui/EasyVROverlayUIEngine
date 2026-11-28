#include "preedit_label.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

using namespace std;

preedit_label::preedit_label(const u32string &name) : label(name)
{
}

void preedit_label::set_context(const input_context_t &context, const u32string &empty_text)
{
    auto retained_owner = get_retained_owner();
    confirmed_range_list = context.confirmed_range_list;
    cursor = min(context.cursor, context.preedit.size());
    active_start = min(context.active_start, context.preedit.size());
    active_length = min(context.active_length, context.preedit.size() - active_start);
    underline_active = context.underline_active;
    show_caret = !context.preedit.empty();

    if(!show_caret)
    {
        scroll_offset = 0.0;
    }

    set_text(show_caret ? context.preedit : empty_text);
    invalidate();
}

void preedit_label::draw_active_underline(easyvrui::render_context &context, const easyvrui::render_rectangle_t &inside, double text_left, double text_bottom, uint32_t foreground) const
{
    if((!underline_active || !show_caret) || (active_length == 0u))
    {
        return;
    }

    const auto &display_text = get_text();
    const double ACTIVE_LEFT = text_left + context.measure(display_text.substr(0u, active_start), get_font());
    const double ACTIVE_RIGHT = text_left + context.measure(display_text.substr(0u, active_start + active_length), get_font());
    const double VISIBLE_RIGHT = min(ACTIVE_RIGHT, inside.left + inside.width);

    if((VISIBLE_RIGHT <= inside.left) || (ACTIVE_LEFT >= VISIBLE_RIGHT))
    {
        return;
    }

    const double DASH_PERIOD = DASH_LENGTH + DASH_GAP;
    const double UNDERLINE_Y = min(text_bottom + UNDERLINE_GAP, (inside.top + inside.height) - (UNDERLINE_THICKNESS * 0.5));
    double dash_left = ACTIVE_LEFT;

    if(dash_left < inside.left)
    {
        dash_left += floor((inside.left - dash_left) / DASH_PERIOD) * DASH_PERIOD;
    }

    for(;dash_left < VISIBLE_RIGHT;dash_left += DASH_PERIOD)
    {
        const double LEFT = max(dash_left, inside.left);
        const double RIGHT = min(dash_left + DASH_LENGTH, VISIBLE_RIGHT);

        if(LEFT < RIGHT)
        {
            context.draw_line(LEFT, UNDERLINE_Y, RIGHT, UNDERLINE_Y, foreground, UNDERLINE_THICKNESS);
        }
    }
}

void preedit_label::render(easyvrui::render_context &context) const
{
    const auto RECTANGLE = context.get_rectangle(*this);
    context.fill(RECTANGLE, get_background_color());
    const auto INSIDE = easyvrui::render_context::get_inset_rectangle(RECTANGLE, easyvrui::render_style::TEXT_HORIZONTAL_PADDING, easyvrui::render_style::TEXT_HORIZONTAL_PADDING);

    if((INSIDE.width <= 0.0) || (INSIDE.height <= 0.0))
    {
        return;
    }

    const auto &preedit_font = get_font();
    const auto &display_text = get_text();
    const double TEXT_WIDTH = context.measure(display_text, preedit_font);
    const double CARET_WIDTH = show_caret ? context.measure(display_text.substr(0u, min(cursor, display_text.size())), preedit_font) : 0.0;
    const double STROKE_WIDTH = min(CARET_THICKNESS, INSIDE.width);
    const double VISIBLE_WIDTH = INSIDE.width - STROKE_WIDTH;
    scroll_offset = clamp(scroll_offset, 0.0, max(0.0, TEXT_WIDTH - VISIBLE_WIDTH));

    if(CARET_WIDTH < scroll_offset)
    {
        scroll_offset = CARET_WIDTH;
    }
    else if(CARET_WIDTH > (scroll_offset + VISIBLE_WIDTH))
    {
        scroll_offset = CARET_WIDTH - VISIBLE_WIDTH;
    }

    const double TEXT_HEIGHT = min(static_cast<double>(preedit_font.size), INSIDE.height);
    const double TEXT_TOP = INSIDE.top + ((INSIDE.height - TEXT_HEIGHT) * 0.5);
    const double TEXT_BOTTOM = TEXT_TOP + TEXT_HEIGHT;
    const uint32_t FOREGROUND = context.get_foreground(*this);
    auto text_rectangle = INSIDE;
    text_rectangle.left -= scroll_offset;
    text_rectangle.width = max(INSIDE.width, TEXT_WIDTH + CARET_THICKNESS);
    context.push_clip(INSIDE);
    context.draw_text(display_text, preedit_font, text_rectangle, FOREGROUND);

    for(const auto &[start, length] : confirmed_range_list)
    {
        double left = text_rectangle.left + context.measure(display_text.substr(0u, start), preedit_font);
        double right = left + context.measure(display_text.substr(start, length), preedit_font);
        context.draw_line(left, TEXT_BOTTOM, right, TEXT_BOTTOM, FOREGROUND, UNDERLINE_THICKNESS);
    }

    draw_active_underline(context, INSIDE, text_rectangle.left, TEXT_BOTTOM, FOREGROUND);

    if(show_caret)
    {
        const double HALF_STROKE = STROKE_WIDTH * 0.5;
        const double CARET_X = clamp(text_rectangle.left + CARET_WIDTH, INSIDE.left + HALF_STROKE, (INSIDE.left + INSIDE.width) - HALF_STROKE);
        context.draw_line(CARET_X, TEXT_TOP, CARET_X, TEXT_BOTTOM, FOREGROUND, STROKE_WIDTH);
    }

    context.pop_clip();
}