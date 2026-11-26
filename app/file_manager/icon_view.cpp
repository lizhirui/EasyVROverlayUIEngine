#include "icon_view.h"
#include <easyvrui.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
using namespace easyvrui;

double icon_view::get_tile_scale() const
{
    return static_cast<double>(get_font().size) / TILE_REFERENCE_FONT_SIZE;
}

double icon_view::get_text_line_height() const
{
    double ratio = (mode == file_view_mode_t::tiles) ? (TILE_TEXT_LINE_HEIGHT / TILE_REFERENCE_FONT_SIZE) : TEXT_LINE_HEIGHT_RATIO;
    return ceil(static_cast<double>(get_font().size) * ratio);
}

double icon_view::get_tile_capacity_top() const
{
    double scale = get_tile_scale();
    return max(TILE_CAPACITY_TOP * scale, (TILE_NAME_TOP * scale) + get_text_line_height());
}

double icon_view::get_cell_width(double content_width) const
{
    if(mode == file_view_mode_t::tiles)
    {
        return TILE_WIDTH * get_tile_scale();
    }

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
    if(mode == file_view_mode_t::tiles)
    {
        double scale = get_tile_scale();
        double capacity_bottom = (get_tile_capacity_top() + ((TILE_CAPACITY_HEIGHT + TILE_CAPACITY_TEXT_GAP) * scale)) + get_text_line_height();
        return ceil(max(TILE_HEIGHT * scale, capacity_bottom));
    }

    double line_height = ceil(static_cast<double>(get_font().size) * TEXT_LINE_HEIGHT_RATIO);
    double label_height = line_height * static_cast<double>(ITEM_NAME_LINE_COUNT);

    if(mode == file_view_mode_t::small)
    {
        return max(42.0, line_height + (ITEM_PADDING * 2.0));
    }

    if(mode == file_view_mode_t::medium)
    {
        return max(118.0, (48.0 + (ITEM_PADDING * 2.0)) + label_height);
    }

    if(mode == file_view_mode_t::large)
    {
        return max(172.0, (96.0 + (ITEM_PADDING * 2.0)) + label_height);
    }

    if(mode == file_view_mode_t::extra_large)
    {
        return max(276.0, (192.0 + (ITEM_PADDING * 2.0)) + label_height);
    }

    if(mode == file_view_mode_t::content)
    {
        return max(112.0, ((ITEM_PADDING * 2.0) + label_height) + ((CAPACITY_SECTION_GAP * 2.0) + (CAPACITY_BAR_HEIGHT + line_height)));
    }

    return max(106.0, ((ITEM_PADDING * 2.0) + label_height) + ((CAPACITY_SECTION_GAP * 2.0) + (CAPACITY_BAR_HEIGHT + line_height)));
}

uint64_t icon_view::get_column_count(double content_width) const
{
    return max(uint64_t{1u}, static_cast<uint64_t>(max(0.0, content_width) / get_cell_width(content_width)));
}

double icon_view::get_item_width(double content_width) const
{
    if(mode == file_view_mode_t::tiles)
    {
        return min(content_width, get_cell_width(content_width));
    }

    return content_width / static_cast<double>(get_column_count(content_width));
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

    if(grid::get_row_height() != cell_height)
    {
        grid::set_row_height(cell_height);
    }

    if(grid::get_row_count() != row_count)
    {
        grid::set_row_count(row_count);
    }

    scroll_offset = grid::get_scroll_offset();
}

void icon_view::refresh_layout()
{
    synchronize_scroll_model();
    grid::refresh_layout();
}

uint64_t icon_view::get_maximum_scroll_offset(double content_width) const
{
    uint64_t column_count = get_column_count(content_width);
    uint64_t row_count = (static_cast<uint64_t>(item_list.size()) / column_count) + (((static_cast<uint64_t>(item_list.size()) % column_count) == 0u) ? uint64_t{0u} : uint64_t{1u});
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
    double cell_width = get_item_width(content_width);
    uint64_t column = static_cast<uint64_t>(local_left / cell_width);

    if(column >= column_count)
    {
        return -1;
    }

    uint64_t row = static_cast<uint64_t>(local_top / get_cell_height()) + min(scroll_offset, maximum);
    uint64_t index = (row * column_count) + column;
    return (index < item_list.size()) ? static_cast<int64_t>(index) : -1;
}

bool icon_view::is_blank_at(double local_left, double local_top) const
{
    double width = static_cast<double>(get_rect().width);
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, width - SCROLLBAR_WIDTH) : width;
    return (((local_left >= 0.0) && (local_left < content_width)) && ((local_top >= 0.0) && (local_top < static_cast<double>(get_rect().height)))) && (get_item_at(local_left, local_top) < 0);
}

void icon_view::clear_selection()
{
    last_click_index = -1;
    set_selected_index(-1);
}

const vector<u32string> &icon_view::get_label_line_list(render_context &context, const u32string &text, double width, size_t line_count) const
{
    auto key = tuple{text, width, line_count};
    auto cached = label_layout_cache.find(key);

    if(cached != label_layout_cache.end())
    {
        return cached->second;
    }

    vector<u32string> line_list;
    u32string remaining = text;
    replace(remaining.begin(), remaining.end(), U'\r', U' ');
    replace(remaining.begin(), remaining.end(), U'\n', U' ');
    replace(remaining.begin(), remaining.end(), U'\t', U' ');

    for(size_t line = 0u;!remaining.empty() && (line < line_count);line++)
    {
        bool fits = context.measure(remaining, get_font()) <= width;
        bool last_line = (line + size_t{1u}) == line_count;
        u32string suffix = (!fits && last_line) ? U"..." : U"";
        double suffix_width = context.measure(suffix, get_font());

        if(suffix_width > width)
        {
            break;
        }

        size_t first = 0u;
        size_t end = remaining.size();

        while(first < end)
        {
            size_t middle = first + ((end - first) / size_t{2u});
            middle++;

            if(context.measure(remaining.substr(0u, middle), get_font()) <= (width - suffix_width))
            {
                first = middle;
            }
            else
            {
                end = middle - size_t{1u};
            }
        }

        line_list.push_back(remaining.substr(0u, first) + suffix);
        remaining.erase(0u, first);
    }

    return label_layout_cache.emplace(move(key), move(line_list)).first->second;
}

void icon_view::draw_label(render_context &context, const u32string &text, const render_rectangle_t &rectangle, size_t line_count) const
{
    if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
    {
        return;
    }

    double line_height = get_text_line_height();
    size_t visible_line_count = min(line_count, static_cast<size_t>(rectangle.height / line_height));
    const auto &line_list = get_label_line_list(context, text, rectangle.width, visible_line_count);
    context.push_clip(rectangle);

    for(size_t line = 0u;line < line_list.size();line++)
    {
        context.draw_text(line_list[line], get_font(), render_rectangle_t{rectangle.left, rectangle.top + (static_cast<double>(line) * line_height), rectangle.width, line_height}, get_foreground_color());
    }

    context.pop_clip();
}

void icon_view::draw_capacity(render_context &context, const render_rectangle_t &rectangle, const icon_view_item_t &item, double bar_height, double text_gap) const
{
    if((!item.capacity_available || (item.total_byte_count == 0u)) || (rectangle.width <= 0.0))
    {
        return;
    }

    double free_ratio = min(1.0, static_cast<double>(item.free_byte_count) / static_cast<double>(item.total_byte_count));
    uint32_t color = (free_ratio < LOW_SPACE_FREE_RATIO) ? CAPACITY_LOW_SPACE_COLOR : CAPACITY_FILL_COLOR;
    render_rectangle_t track{rectangle.left, rectangle.top, rectangle.width, bar_height};
    context.fill(track, CAPACITY_TRACK_COLOR);
    context.fill(render_rectangle_t{track.left, track.top, track.width * (1.0 - free_ratio), track.height}, color);
    context.outline(track, CAPACITY_BORDER_COLOR);
    double detail_top = rectangle.top + (bar_height + text_gap);
    draw_label(context, item.detail, render_rectangle_t{rectangle.left, detail_top, rectangle.width, max(0.0, (rectangle.top + rectangle.height) - detail_top)});
}

void icon_view::draw_tile_item(render_context &context, const render_rectangle_t &rectangle, const icon_view_item_t &item) const
{
    double scale = get_tile_scale();
    double icon_size = static_cast<double>(get_icon_size(mode, get_font()));

    if(item.icon)
    {
        context.draw_image(*item.icon, render_rectangle_t{rectangle.left + (TILE_ICON_LEFT * scale), rectangle.top + ((rectangle.height - icon_size) * 0.5), icon_size, icon_size});
    }

    double text_left = rectangle.left + (TILE_TEXT_LEFT * scale);
    double text_width = max(0.0, rectangle.width - ((TILE_TEXT_LEFT + TILE_TEXT_RIGHT) * scale));
    double line_height = get_text_line_height();

    if(item.capacity_available && (item.total_byte_count != 0u))
    {
        draw_label(context, item.name, render_rectangle_t{text_left, rectangle.top + (TILE_NAME_TOP * scale), text_width, line_height});
        double capacity_top = rectangle.top + get_tile_capacity_top();
        draw_capacity(context, render_rectangle_t{text_left, capacity_top, text_width, max(0.0, (rectangle.top + rectangle.height) - capacity_top)}, item, TILE_CAPACITY_HEIGHT * scale, TILE_CAPACITY_TEXT_GAP * scale);
        return;
    }

    const auto &line_list = get_label_line_list(context, item.name, text_width, ITEM_NAME_LINE_COUNT);
    double name_height = line_height * static_cast<double>(line_list.size());
    bool show_type = !item.drive && !item.type.empty();
    double text_height = name_height + (show_type ? line_height : 0.0);
    double text_top = rectangle.top + ((rectangle.height - text_height) * 0.5);
    draw_label(context, item.name, render_rectangle_t{text_left, text_top, text_width, name_height}, ITEM_NAME_LINE_COUNT);

    if(show_type)
    {
        draw_label(context, item.type, render_rectangle_t{text_left, text_top + name_height, text_width, line_height});
    }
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

    if(mode == file_view_mode_t::tiles)
    {
        draw_tile_item(context, rectangle, item);
        return;
    }

    double icon_size = static_cast<double>(get_icon_size(mode, get_font()));

    if(((mode == file_view_mode_t::medium) || (mode == file_view_mode_t::large)) || (mode == file_view_mode_t::extra_large))
    {
        double icon_left = rectangle.left + ((rectangle.width - icon_size) * 0.5);

        if(item.icon)
        {
            context.draw_image(*item.icon, render_rectangle_t{icon_left, rectangle.top + ITEM_PADDING, icon_size, icon_size});
        }

        double text_top = rectangle.top + (icon_size + ITEM_PADDING);
        draw_label(context, item.name, render_rectangle_t{rectangle.left + ITEM_PADDING, text_top, max(0.0, rectangle.width - (ITEM_PADDING * 2.0)), max(0.0, (rectangle.top + rectangle.height) - text_top)}, ITEM_NAME_LINE_COUNT);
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
        draw_label(context, item.name, render_rectangle_t{text_left, rectangle.top + ITEM_PADDING, text_width, rectangle.height - ITEM_PADDING});
        return;
    }

    double line_height = ceil(static_cast<double>(get_font().size) * TEXT_LINE_HEIGHT_RATIO);
    double name_height = line_height * static_cast<double>(ITEM_NAME_LINE_COUNT);
    double capacity_height = line_height + (CAPACITY_BAR_HEIGHT + CAPACITY_SECTION_GAP);

    if(item.capacity_available)
    {
        double available_name_height = max(0.0, (rectangle.height - (ITEM_PADDING * 2.0)) - (capacity_height + CAPACITY_SECTION_GAP));
        name_height = min(line_height * static_cast<double>(ITEM_NAME_LINE_COUNT), available_name_height);
    }

    draw_label(context, item.name, render_rectangle_t{text_left, rectangle.top + ITEM_PADDING, text_width, name_height}, ITEM_NAME_LINE_COUNT);
    double detail_top = (rectangle.top + ITEM_PADDING) + (name_height + CAPACITY_SECTION_GAP);
    render_rectangle_t detail_rectangle{text_left, detail_top, text_width, max(0.0, (rectangle.top + rectangle.height) - (detail_top + ITEM_PADDING))};

    if(item.capacity_available)
    {
        draw_capacity(context, detail_rectangle, item, CAPACITY_BAR_HEIGHT, CAPACITY_SECTION_GAP);
    }
    else if(!item.drive)
    {
        draw_label(context, item.type, detail_rectangle);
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

icon_view::scrollbar_geometry_t icon_view::get_scrollbar_geometry() const
{
    double width = static_cast<double>(get_rect().width);
    double height = static_cast<double>(get_rect().height);
    double content_width = max(1.0, width - SCROLLBAR_WIDTH);
    uint64_t maximum = get_maximum_scroll_offset(content_width);
    scrollbar_geometry_t geometry;
    geometry.track = render_rectangle_t{content_width, 0.0, max(0.0, width - content_width), height};
    geometry.maximum = maximum;

    if((maximum == 0u) || !get_vertical_scrollbar_visible())
    {
        return geometry;
    }

    uint64_t column_count = get_column_count(content_width);
    uint64_t count = static_cast<uint64_t>(item_list.size());
    uint64_t row_count = (count / column_count) + (((count % column_count) == 0u) ? uint64_t{0u} : uint64_t{1u});
    double visible_ratio = min(1.0, height / (static_cast<double>(row_count) * get_cell_height()));
    double thumb_height = min(height, max(SCROLLBAR_MINIMUM_THUMB_HEIGHT, height * visible_ratio));
    geometry.travel = max(0.0, height - thumb_height);
    double progress = static_cast<double>(grid::get_scroll_offset()) / static_cast<double>(maximum);
    geometry.thumb = render_rectangle_t{content_width, geometry.travel * progress, geometry.track.width, thumb_height};
    return geometry;
}

bool icon_view::begin_scrollbar_drag(double local_left, double local_top)
{
    auto geometry = get_scrollbar_geometry();

    if((!get_vertical_scrollbar_visible() || (local_left < geometry.track.left)) || ((local_left >= (geometry.track.left + geometry.track.width)) || ((local_top < geometry.track.top) || (local_top >= (geometry.track.top + geometry.track.height)))))
    {
        return false;
    }

    scrollbar_dragging = true;
    pressed_index = -1;
    hovered_index = -1;
    bool on_thumb = (local_top >= geometry.thumb.top) && (local_top < (geometry.thumb.top + geometry.thumb.height));
    scrollbar_drag_offset = on_thumb ? (local_top - geometry.thumb.top) : (geometry.thumb.height * 0.5);
    update_scrollbar_drag(local_left, local_top);
    return true;
}

void icon_view::update_scrollbar_drag(double, double local_top)
{
    if(!scrollbar_dragging)
    {
        return;
    }

    auto geometry = get_scrollbar_geometry();

    if((geometry.maximum == 0u) || (geometry.travel <= 0.0))
    {
        grid::set_scroll_offset(0u);
        return;
    }

    double position = clamp(local_top - scrollbar_drag_offset, 0.0, geometry.travel);
    auto offset = static_cast<uint64_t>(round((position / geometry.travel) * static_cast<double>(geometry.maximum)));
    grid::set_scroll_offset(min(offset, geometry.maximum));
}

void icon_view::end_scrollbar_drag()
{
    scrollbar_dragging = false;
}

icon_view::icon_view(const u32string &name) : grid(name)
{
    grid::set_header_height(0u);
    grid::set_selection_mode(grid_selection_mode_t::row);
    grid::set_read_only(true);

    grid::on_viewport_changed += [this](control_base &, event_args_t &)
    {
        scroll_offset = grid::get_scroll_offset();
    };
}

uint32_t icon_view::get_icon_size(file_view_mode_t mode, const font_t &font)
{
    if((mode == file_view_mode_t::details) || (mode == file_view_mode_t::list))
    {
        return DETAIL_ICON_SIZE;
    }

    if(mode == file_view_mode_t::small)
    {
        return SMALL_ICON_SIZE;
    }

    if(mode == file_view_mode_t::large)
    {
        return LARGE_ICON_SIZE;
    }

    if(mode == file_view_mode_t::extra_large)
    {
        return EXTRA_LARGE_ICON_SIZE;
    }

    if(mode == file_view_mode_t::tiles)
    {
        double size = ceil(static_cast<double>(MEDIUM_ICON_SIZE) * (static_cast<double>(font.size) / TILE_REFERENCE_FONT_SIZE));
        return static_cast<uint32_t>(min(size, static_cast<double>(numeric_limits<uint32_t>::max())));
    }

    return MEDIUM_ICON_SIZE;
}

bool icon_view::is_focusable() const
{
    return true;
}

void icon_view::set_item_list(vector<icon_view_item_t> value)
{
    auto validate_index = [&](int64_t &index)
    {
        if(index < 0)
        {
            return;
        }

        auto offset = static_cast<size_t>(index);

        if((((offset >= item_list.size()) || (offset >= value.size())) || (item_list[offset].path != value[offset].path)) || (item_list[offset].id != value[offset].id))
        {
            index = -1;
        }
    };

    validate_index(pressed_index);
    validate_index(last_click_index);

    if((value.size() != item_list.size()) || !equal(value.begin(), value.end(), item_list.begin(), [](const icon_view_item_t &first, const icon_view_item_t &second)
    {
        return ((first.name == second.name) && (first.type == second.type)) && (first.detail == second.detail);

    }))
    {
        label_layout_cache.clear();
    }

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
    if(mode == value)
    {
        synchronize_scroll_model();
        return;
    }

    end_scrollbar_drag();
    mode = value;
    grid::set_scroll_offset(0u);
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

uint64_t icon_view::find_visible_item_index() const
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

    if(value >= 0)
    {
        reveal_item(static_cast<uint64_t>(value));
    }

    invalidate();
    event_args_t event;
    on_selection_changed.call(*this, event);
}

void icon_view::reveal_item(uint64_t index)
{
    if(index >= static_cast<uint64_t>(item_list.size()))
    {
        return;
    }

    double width = static_cast<double>(get_rect().width);
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, width - SCROLLBAR_WIDTH) : width;
    uint64_t row = index / get_column_count(content_width);
    uint64_t visible_count = max(uint64_t{1u}, get_rect().height / get_row_height());
    uint64_t first = grid::get_scroll_offset();

    if(row < first)
    {
        grid::set_scroll_offset(row);
    }
    else if((row - first) >= visible_count)
    {
        grid::set_scroll_offset((row - visible_count) + uint64_t{1u});
    }
}

void icon_view::process_input(control_input_event_args_t &event)
{
    if(scrollbar_dragging && ((event.type == control_input_type_t::pointer_move) || ((event.type == control_input_type_t::pointer_down) || (event.type == control_input_type_t::click))))
    {
        return;
    }

    if(event.type == control_input_type_t::scroll)
    {
        grid::process_input(event);
        return;
    }

    text_control::process_input(event);

    if(event.type == control_input_type_t::pointer_leave)
    {
        hovered_index = -1;
        invalidate();
        return;
    }

    if((event.type == control_input_type_t::pointer_move) || (event.type == control_input_type_t::pointer_down))
    {
        auto rectangle = get_absolute_rectangle();
        double left = event.left - static_cast<double>(rectangle.left);
        double top = event.top - static_cast<double>(rectangle.top);
        int64_t hovered = get_item_at(left, top);

        if(hovered_index != hovered)
        {
            hovered_index = hovered;
            invalidate();
        }

        if(event.type == control_input_type_t::pointer_down)
        {
            pressed_index = hovered;
        }

        return;
    }

    if(event.type == control_input_type_t::click)
    {
        int64_t index = pressed_index;
        pressed_index = -1;
        auto rectangle = get_absolute_rectangle();
        double left = event.left - static_cast<double>(rectangle.left);
        double top = event.top - static_cast<double>(rectangle.top);

        if(index < 0)
        {
            if(get_clear_selection_on_blank_click() && is_blank_at(left, top))
            {
                clear_selection();
            }

            return;
        }

        if((static_cast<size_t>(index) >= item_list.size()) || (index != get_item_at(left, top)))
        {
            return;
        }

        set_selected_index(index);
        auto now = chrono::steady_clock::now();

        if((index == last_click_index) && ((now - last_click_time) <= DOUBLE_CLICK_INTERVAL))
        {
            icon_view_item_event_args_t activated{static_cast<size_t>(index)};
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

    if((event.type == control_input_type_t::key_down) && !event.key.empty())
    {
        if(!get_enabled() || !get_visible())
        {
            return;
        }

        auto key = parse_keyboard_key(event.key);

        if((key == keyboard_key_t::enter) && (selected_index >= 0))
        {
            icon_view_item_event_args_t activated{static_cast<size_t>(selected_index)};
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
            grid::set_scroll_offset(row);
        }
        else if((row - scroll_offset) >= visible_row_count)
        {
            grid::set_scroll_offset((row - visible_row_count) + 1u);
        }

        last_click_index = -1;
        pressed_index = -1;
        set_selected_index(static_cast<int64_t>(next));
    }
}

void icon_view::render(render_context &context) const
{
    render_rectangle_t rectangle = context.get_rectangle(*this);
    auto signature = tuple{get_font(), rectangle.width, mode};

    if(!label_layout_signature || ((*label_layout_signature) != signature))
    {
        label_layout_cache.clear();
        label_layout_signature = move(signature);
    }

    context.fill(rectangle, get_background_color());
    double content_width = get_vertical_scrollbar_visible() ? max(1.0, rectangle.width - SCROLLBAR_WIDTH) : rectangle.width;
    uint64_t maximum = get_maximum_scroll_offset(content_width);
    uint64_t column_count = get_column_count(content_width);
    double cell_width = get_item_width(content_width);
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
        context.push_clip(cell);
        draw_item(context, cell, item_list[static_cast<size_t>(index)], selected_index == static_cast<int64_t>(index), hovered_index == static_cast<int64_t>(index));
        context.pop_clip();
    }

    draw_scrollbar(context, rectangle, content_width);
    context.pop_clip();
    context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
}