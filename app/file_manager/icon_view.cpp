#include "icon_view.h"
#include "drawing_image.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/control/property.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/render/render_context.h"
#include "easyvr/render/render_style.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
using namespace easyvr;

double icon_view::get_cell_width(double content_width) const
{
    if(mode == file_view_mode_t::content)
    {
        return content_width;
    }

    if(mode == file_view_mode_t::small)
    {
        return 180.0;
    }

    if(mode == file_view_mode_t::medium)
    {
        return 180.0;
    }

    if(mode == file_view_mode_t::large)
    {
        return 220.0;
    }

    if(mode == file_view_mode_t::extra_large)
    {
        return 280.0;
    }

    return 300.0;
}

double icon_view::get_cell_height() const
{
    if(mode == file_view_mode_t::small)
    {
        return 42.0;
    }

    if(mode == file_view_mode_t::medium)
    {
        return 118.0;
    }

    if(mode == file_view_mode_t::large)
    {
        return 172.0;
    }

    if(mode == file_view_mode_t::extra_large)
    {
        return 276.0;
    }

    if(mode == file_view_mode_t::content)
    {
        return 112.0;
    }

    return 106.0;
}

uint64_t icon_view::get_column_count(double content_width) const
{
    return max(uint64_t{1u}, static_cast<uint64_t>(max(0.0, content_width) / get_cell_width(content_width)));
}

uint64_t icon_view::get_visible_item_count() const
{
    double width = static_cast<double>(get_rect().width);
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, width - SCROLLBAR_WIDTH) : width;
    uint64_t column_count = get_column_count(content_width);
    uint64_t visible_row_count = max(uint64_t{1u}, static_cast<uint64_t>(ceil(static_cast<double>(get_rect().height) / get_cell_height())));
    return column_count * visible_row_count;
}

void icon_view::synchronize_scroll_model()
{
    double width = static_cast<double>(get_rect().width);
    uint64_t visible_row_count = max(uint64_t{1u}, static_cast<uint64_t>(static_cast<double>(get_rect().height) / get_cell_height()));
    uint64_t full_column_count = get_column_count(width);
    uint64_t full_row_count = (static_cast<uint64_t>(item_list.size()) / full_column_count) + (((item_list.size() % full_column_count) == 0u) ? 0u : 1u);
    double content_width = (full_row_count > visible_row_count) ? max(1.0, width - SCROLLBAR_WIDTH) : width;
    uint64_t column_count = get_column_count(content_width);
    uint64_t row_count = (static_cast<uint64_t>(item_list.size()) / column_count) + (((item_list.size() % column_count) == 0u) ? 0u : 1u);
    uint64_t cell_height = static_cast<uint64_t>(get_cell_height());

    if(listview::get_row_height() != cell_height)
    {
        listview::set_row_height(cell_height);
    }

    if(listview::get_row_list().size() != static_cast<size_t>(row_count))
    {
        listview::set_row_list(vector<listview_row_t>(static_cast<size_t>(row_count)));
    }

    scroll_offset = listview::get_scroll_offset();
}

uint64_t icon_view::get_maximum_scroll_offset(double content_width) const
{
    uint64_t column_count = get_column_count(content_width);
    uint64_t row_count = ((static_cast<uint64_t>(item_list.size()) + column_count) - uint64_t{1u}) / column_count;
    uint64_t visible_row_count = max(uint64_t{1u}, static_cast<uint64_t>(static_cast<double>(get_rect().height) / get_cell_height()));
    return row_count - min(row_count, visible_row_count);
}

int64_t icon_view::get_item_at(double local_left, double local_top) const
{
    double width = static_cast<double>(get_rect().width);
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, width - SCROLLBAR_WIDTH) : width;
    uint64_t maximum = get_maximum_scroll_offset(content_width);

    if(((local_left < 0.0) || (local_left >= content_width)) || ((local_top < 0.0) || (local_top >= static_cast<double>(get_rect().height))))
    {
        return -1;
    }

    uint64_t column_count = get_column_count(content_width);
    double cell_width = content_width / static_cast<double>(column_count);
    uint64_t column = static_cast<uint64_t>(local_left / cell_width);
    uint64_t row = static_cast<uint64_t>(local_top / get_cell_height()) + min(scroll_offset, maximum);
    uint64_t index = (row * column_count) + column;
    return (index < item_list.size()) ? static_cast<int64_t>(index) : -1;
}

void icon_view::draw_item(render_context &context, const render_rectangle_t &rectangle, const icon_view_item_t &item, bool selected, bool hovered) const
{
    if(selected)
    {
        context.fill(rectangle, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
    }
    else if(hovered)
    {
        context.fill(rectangle, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
    }

    uint32_t foreground = get_foreground_color();
    double icon_size = (mode == file_view_mode_t::small) ? 16.0 : ((mode == file_view_mode_t::medium) ? 48.0 : ((mode == file_view_mode_t::large) ? 96.0 : ((mode == file_view_mode_t::extra_large) ? 192.0 : 48.0)));

    if(((mode == file_view_mode_t::medium) || (mode == file_view_mode_t::large)) || (mode == file_view_mode_t::extra_large))
    {
        double icon_left = rectangle.left + ((rectangle.width - icon_size) * 0.5);

        if(item.icon)
        {
            context.draw_image(*item.icon, render_rectangle_t{icon_left, rectangle.top + ITEM_PADDING, icon_size, icon_size});
        }

        context.draw_text(item.name, get_font(), render_rectangle_t{rectangle.left + ITEM_PADDING, (rectangle.top + icon_size) + ITEM_PADDING, max(0.0, rectangle.width - (ITEM_PADDING * 2.0)), max(0.0, (rectangle.height - icon_size) - ITEM_PADDING)}, foreground, true);
        return;
    }

    if(item.icon)
    {
        context.draw_image(*item.icon, render_rectangle_t{rectangle.left + ITEM_PADDING, rectangle.top + ITEM_PADDING, icon_size, icon_size});
    }

    double text_left = (rectangle.left + icon_size) + (ITEM_PADDING * 2.0);
    double text_width = max(0.0, ((rectangle.left + rectangle.width) - text_left) - ITEM_PADDING);

    if(mode == file_view_mode_t::small)
    {
        context.draw_text(item.name, get_font(), render_rectangle_t{text_left, rectangle.top + ITEM_PADDING, text_width, rectangle.height - ITEM_PADDING}, foreground);
        return;
    }

    context.draw_text(item.name, get_font(), render_rectangle_t{text_left, rectangle.top + ITEM_PADDING, text_width, 28.0}, foreground);
    context.draw_text(item.type, get_font(), render_rectangle_t{text_left, rectangle.top + 36.0, text_width, 25.0}, foreground);

    if(item.capacity_available)
    {
        render_rectangle_t detail_rectangle{rectangle.left + ITEM_PADDING, rectangle.top + 65.0, max(0.0, rectangle.width - (ITEM_PADDING * 2.0)), 25.0};
        font_t detail_font = get_font();
        detail_font.size = min(detail_font.size, font_t::DEFAULT_SIZE);

        while((detail_font.size > 1u) && (context.measure(item.detail, detail_font) > detail_rectangle.width))
        {
            detail_font.size--;
        }

        context.push_clip(detail_rectangle);
        context.draw_text(item.detail, detail_font, detail_rectangle, foreground);
        context.pop_clip();
    }
    else
    {
        context.draw_text(item.detail, get_font(), render_rectangle_t{text_left, rectangle.top + 65.0, text_width, 25.0}, foreground);
    }

    if(item.capacity_available && (item.total_byte_count > 0u))
    {
        double bar_left = rectangle.left + ITEM_PADDING;
        double bar_width = max(0.0, rectangle.width - (ITEM_PADDING * 2.0));
        double bar_top = (rectangle.top + rectangle.height) - 12.0;
        double ratio = 1.0 - min(1.0, static_cast<double>(item.free_byte_count) / static_cast<double>(item.total_byte_count));
        context.fill(render_rectangle_t{bar_left, bar_top, bar_width, 6.0}, CAPACITY_TRACK_COLOR);
        context.fill(render_rectangle_t{bar_left, bar_top, bar_width * ratio, 6.0}, CAPACITY_FILL_COLOR);
    }
}

void icon_view::draw_scrollbar(render_context &context, const render_rectangle_t &rectangle, double content_width) const
{
    uint64_t maximum = get_maximum_scroll_offset(content_width);

    if(maximum == 0u)
    {
        return;
    }

    render_rectangle_t track{rectangle.left + content_width, rectangle.top, rectangle.width - content_width, rectangle.height};
    context.fill(track, render_style::SCROLLBAR_TRACK_COLOR);
    uint64_t column_count = get_column_count(content_width);
    uint64_t row_count = ((static_cast<uint64_t>(item_list.size()) + column_count) - uint64_t{1u}) / column_count;
    double visible_ratio = min(1.0, rectangle.height / (static_cast<double>(row_count) * get_cell_height()));
    double thumb_height = min(track.height, max(SCROLLBAR_MINIMUM_THUMB_HEIGHT, track.height * visible_ratio));
    double progress = static_cast<double>(min(scroll_offset, maximum)) / static_cast<double>(maximum);
    context.fill(render_rectangle_t{track.left, track.top + ((track.height - thumb_height) * progress), track.width, thumb_height}, render_style::SCROLLBAR_THUMB_COLOR);
}

icon_view::icon_view(const u32string &name) : listview(name)
{
    listview::set_header_height(0u);
    listview::set_column_list({});

    listview::on_scroll_offset_changed += [this](control_base &, event_data_t &event)
    {
        scroll_offset = listview::get_scroll_offset();
        invalidate();
        on_scroll_offset_changed.call(*this, event);
    };
}

bool icon_view::is_focusable() const
{
    return true;
}

void icon_view::set_item_list(vector<icon_view_item_t> value)
{
    item_list = move(value);

    if((selected_index >= 0) && (static_cast<size_t>(selected_index) >= item_list.size()))
    {
        selected_index = -1;
    }

    synchronize_scroll_model();
    invalidate();
}

void icon_view::set_mode(file_view_mode_t value)
{
    mode = value;
    listview::set_scroll_offset(0u);
    synchronize_scroll_model();
    hovered_index = -1;
    pressed_index = -1;
    last_click_index = -1;
    invalidate();
}

int64_t icon_view::get_selected_index() const
{
    return selected_index;
}

uint64_t icon_view::get_scroll_offset() const
{
    return scroll_offset;
}

uint64_t icon_view::get_first_visible_index() const
{
    double width = static_cast<double>(get_rect().width);
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, width - SCROLLBAR_WIDTH) : width;
    return scroll_offset * get_column_count(content_width);
}

uint64_t icon_view::get_visible_count() const
{
    return get_visible_item_count();
}

void icon_view::set_selected_index(int64_t value)
{
    if((value < -1) || ((value >= 0) && (static_cast<size_t>(value) >= item_list.size())))
    {
        throw out_of_range("Icon view selection is outside the item list");
    }

    if(value == selected_index)
    {
        return;
    }

    selected_index = value;
    invalidate();
    event_data_t event{*this, {}, U"selection_changed"};
    event.data.insert(U"index", value);
    on_selection_changed.call(*this, event);
}

void icon_view::process_input(event_data_t &event)
{
    if(event.name == U"scroll")
    {
        listview::process_input(event);
        return;
    }

    text_control::process_input(event);

    if(event.name == U"pointer_leave")
    {
        hovered_index = -1;
        invalidate();
        return;
    }

    if((event.name == U"pointer_move") || (event.name == U"pointer_down"))
    {
        auto rectangle = get_runtime().get_absolute_rect(*this);
        double left = event.data.get_property<double>(U"left") - static_cast<double>(rectangle.left);
        double top = event.data.get_property<double>(U"top") - static_cast<double>(rectangle.top);
        int64_t hovered = get_item_at(left, top);

        if(hovered_index != hovered)
        {
            hovered_index = hovered;
            invalidate();
        }

        if(event.name == U"pointer_down")
        {
            pressed_index = hovered;
        }

        return;
    }

    if(event.name == U"click")
    {
        int64_t index = pressed_index;
        pressed_index = -1;

        if(index < 0)
        {
            return;
        }

        set_selected_index(index);
        auto now = chrono::steady_clock::now();

        if((index == last_click_index) && ((now - last_click_time) <= DOUBLE_CLICK_INTERVAL))
        {
            event_data_t activated{*this, {}, U"item_double_click"};
            activated.data.insert(U"index", static_cast<uint64_t>(index));
            on_item_double_click.call(*this, activated);
            last_click_index = -1;
        }
        else
        {
            last_click_index = index;
            last_click_time = now;
        }

        return;
    }

    if((event.name == U"key_down") && event.data.contains(U"key"))
    {
        if(!get_enabled() || !get_visible())
        {
            return;
        }

        auto key = parse_keyboard_key(event.data.get_property<u32string>(U"key"));

        if((key == keyboard_key_t::enter) && (selected_index >= 0))
        {
            event_data_t activated{*this, {}, U"item_double_click"};
            activated.data.insert(U"index", static_cast<uint64_t>(selected_index));
            on_item_double_click.call(*this, activated);
            return;
        }

        bool backward = (key == keyboard_key_t::left) || (key == keyboard_key_t::up);
        bool forward = (key == keyboard_key_t::right) || (key == keyboard_key_t::down);

        if((!backward && !forward) || item_list.empty())
        {
            return;
        }

        synchronize_scroll_model();
        double width = static_cast<double>(get_rect().width);
        double content_width = get_vertical_scrollbar_visible() ? max(1.0, width - SCROLLBAR_WIDTH) : width;
        uint64_t column_count = get_column_count(content_width);
        uint64_t last = static_cast<uint64_t>(item_list.size()) - 1u;
        uint64_t next = (selected_index < 0) ? 0u : static_cast<uint64_t>(selected_index);

        if(selected_index >= 0)
        {
            uint64_t distance = 1u;

            if(key == keyboard_key_t::up)
            {
                distance = (next >= column_count) ? column_count : 0u;
            }
            else if(key == keyboard_key_t::down)
            {
                distance = ((next / column_count) < (last / column_count)) ? column_count : 0u;
            }

            next = backward ? (next - min(next, distance)) : (next + min(last - next, distance));
        }

        uint64_t row = next / column_count;
        uint64_t visible_row_count = max(uint64_t{1u}, static_cast<uint64_t>(static_cast<double>(get_rect().height) / get_cell_height()));

        if(row < scroll_offset)
        {
            listview::set_scroll_offset(row);
        }
        else if((row - scroll_offset) >= visible_row_count)
        {
            listview::set_scroll_offset((row - visible_row_count) + 1u);
        }

        last_click_index = -1;
        pressed_index = -1;
        set_selected_index(static_cast<int64_t>(next));
    }
}

void icon_view::render(render_context &context) const
{
    render_rectangle_t rectangle = context.get_rectangle(*this);
    context.fill(rectangle, get_background_color());
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, rectangle.width - SCROLLBAR_WIDTH) : rectangle.width;
    uint64_t maximum = get_maximum_scroll_offset(content_width);
    uint64_t column_count = get_column_count(content_width);
    double cell_width = content_width / static_cast<double>(column_count);
    double cell_height = get_cell_height();
    uint64_t first_row = min(scroll_offset, maximum);
    uint64_t first_index = first_row * column_count;
    context.push_clip(rectangle);

    for(uint64_t index = first_index;index < item_list.size();index++)
    {
        uint64_t relative = index - first_index;
        uint64_t row = relative / column_count;
        uint64_t column = relative % column_count;
        double top = rectangle.top + (static_cast<double>(row) * cell_height);

        if(top >= (rectangle.top + rectangle.height))
        {
            break;
        }

        render_rectangle_t cell{rectangle.left + (static_cast<double>(column) * cell_width), top, cell_width, cell_height};
        draw_item(context, cell, item_list[static_cast<size_t>(index)], selected_index == static_cast<int64_t>(index), hovered_index == static_cast<int64_t>(index));
    }

    draw_scrollbar(context, rectangle, content_width);
    context.pop_clip();
    context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
}