#include "listbox.h"
#include "scrollpanel.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace easyvr
{
    using namespace std;

    uint64_t listbox::get_visible_row_count() const
    {
        return max(uint64_t{1u}, static_cast<uint64_t>(scrollpanel::get_unclipped_rectangle(*this).height) / get_row_height());
    }

    bool listbox::is_blank_at(double local_left, double local_top) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double width = rectangle.width;
        double height = rectangle.height;
        double content_width = width - (get_vertical_scrollbar_visible() ? min(width, SCROLLBAR_WIDTH) : 0.0);

        if((!isfinite(local_left) || !isfinite(local_top)) || (((local_left < 0.0) || (local_left >= content_width)) || ((local_top < 0.0) || (local_top >= height))))
        {
            return false;
        }

        return (local_top / static_cast<double>(get_row_height())) >= static_cast<double>(static_cast<uint64_t>(get_item_list().size()) - min(static_cast<uint64_t>(get_item_list().size()), get_scroll_offset()));
    }

    uint64_t listbox::get_maximum_scroll_offset() const
    {
        uint64_t count = static_cast<uint64_t>(get_item_list().size());
        uint64_t visible_count = get_visible_row_count();
        return count - min(count, visible_count);
    }

    listbox::scrollbar_geometry_t listbox::get_scrollbar_geometry() const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double width = rectangle.width;
        double height = rectangle.height;
        double strip_width = min(width, SCROLLBAR_WIDTH);
        scrollbar_geometry_t result;
        result.track = {width - strip_width, 0.0, strip_width, height};
        result.maximum_offset = get_maximum_scroll_offset();

        if(result.maximum_offset == 0u)
        {
            return result;
        }

        double visible_ratio = (height / static_cast<double>(get_row_height())) / static_cast<double>(get_item_list().size());
        double thumb_height = clamp(height * visible_ratio, min(height * 0.5, MINIMUM_SCROLLBAR_THUMB_HEIGHT), height);
        result.travel = height - thumb_height;
        double thumb_top = result.travel * (static_cast<double>(get_scroll_offset()) / static_cast<double>(result.maximum_offset));
        result.thumb = {result.track.left, thumb_top, strip_width, thumb_height};
        return result;
    }

    void listbox::process_property_change(event_data_t &event)
    {
        const auto &key = event.data.get_property<u32string>(U"property");

        if(((key == U"rect") || (key == U"row_height")) || (key == U"item_list"))
        {
            end_scrollbar_drag();

            if(scroll_offset > get_maximum_scroll_offset())
            {
                set_scroll_offset(get_maximum_scroll_offset());
            }
        }

        if(((key == U"visible") && !get_visible()) || ((key == U"enabled") && !get_enabled()))
        {
            end_scrollbar_drag();
        }

        item_control::process_property_change(event);
    }

    listbox::listbox(const u32string &name) : item_control(name, U"listbox")
    {
        set_row_height(DEFAULT_ROW_HEIGHT);
    }

    void listbox::end_scrollbar_drag()
    {
        if(scrollbar_drag)
        {
            scrollbar_drag = false;
            invalidate();
        }
    }

    bool listbox::get_vertical_scrollbar_visible() const
    {
        return get_maximum_scroll_offset() > 0u;
    }

    bool listbox::is_scrollbar_at(double local_x, double local_y) const
    {
        if((!isfinite(local_x) || !isfinite(local_y)) || !get_vertical_scrollbar_visible())
        {
            return false;
        }

        auto geometry = get_scrollbar_geometry();
        return ((local_x >= geometry.track.left) && (local_x < (geometry.track.left + geometry.track.width))) && ((local_y >= 0.0) && (local_y < geometry.track.height));
    }

    bool listbox::begin_scrollbar_drag(double local_x, double local_y)
    {
        end_scrollbar_drag();

        if((!get_enabled() || !get_visible()) || !is_scrollbar_at(local_x, local_y))
        {
            return false;
        }

        auto geometry = get_scrollbar_geometry();
        uint64_t offset = get_scroll_offset();
        uint64_t page = get_visible_row_count();

        if(local_y < geometry.thumb.top)
        {
            set_scroll_offset(offset - min(offset, page));
        }
        else if(local_y >= (geometry.thumb.top + geometry.thumb.height))
        {
            set_scroll_offset(offset + min(geometry.maximum_offset - offset, page));
        }

        if(((!get_enabled() || !get_visible()) || get_disposed()) || !get_vertical_scrollbar_visible())
        {
            return false;
        }

        geometry = get_scrollbar_geometry();
        scrollbar_drag_start_y = local_y;
        scrollbar_drag_start_top = geometry.thumb.top;
        scrollbar_drag = true;
        invalidate();
        return true;
    }

    void listbox::update_scrollbar_drag(double local_x, double local_y)
    {
        if((!scrollbar_drag || !isfinite(local_x)) || !isfinite(local_y))
        {
            return;
        }

        if(((!get_enabled() || !get_visible()) || get_disposed()) || !get_vertical_scrollbar_visible())
        {
            end_scrollbar_drag();
            return;
        }

        auto geometry = get_scrollbar_geometry();

        if(geometry.travel <= numeric_limits<double>::epsilon())
        {
            return;
        }

        double top = clamp(scrollbar_drag_start_top + (local_y - scrollbar_drag_start_y), 0.0, geometry.travel);
        double ratio = top / geometry.travel;

        if(ratio >= 1.0)
        {
            set_scroll_offset(geometry.maximum_offset);
            return;
        }

        double offset = round(ratio * static_cast<double>(geometry.maximum_offset));

        if(offset >= static_cast<double>(geometry.maximum_offset))
        {
            set_scroll_offset(geometry.maximum_offset);
            return;
        }

        set_scroll_offset(static_cast<uint64_t>(offset));
    }

    void listbox::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);

        if(!get_vertical_scrollbar_visible())
        {
            render_item_list(context, rectangle);
            return;
        }

        auto geometry = get_scrollbar_geometry();
        render_rectangle_t content{rectangle.left, rectangle.top, max(0.0, rectangle.width - geometry.track.width), rectangle.height};
        render_item_list(context, content);
        geometry.track.left += rectangle.left;
        geometry.track.top += rectangle.top;
        geometry.thumb.left += rectangle.left;
        geometry.thumb.top += rectangle.top;
        context.push_clip(rectangle);
        context.fill(geometry.track, render_style::WINDOW_BACKGROUND_COLOR);
        bool hover = get_enabled() && context.is_hovered(*this, geometry.track);
        uint32_t thumb_color = (scrollbar_drag || hover) ? render_style::FOCUSED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR;

        if(!get_enabled())
        {
            thumb_color = render_style::get_disabled_color(thumb_color);
        }

        context.fill(geometry.thumb, thumb_color);
        context.pop_clip();
        context.outline(rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
    }
}