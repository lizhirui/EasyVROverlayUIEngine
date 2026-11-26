#include "scrollpanel.h"
#include "common/value_validation.h"
#include "internal/control_access.h"
#include "window.h"
#include "common/value.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    struct scrollpanel::geometry_t
    {
        render_rectangle_t content;
        render_rectangle_t clipped;
    };

    scrollpanel::scrollpanel(const u32string &name) : container_control(name, U"scrollpanel")
    {
        set_background_color(0u);
    }

    void scrollpanel::notify_control_added(control &child, size_t index)
    {
        refresh_layout();
        container_control::notify_control_added(child, index);
    }

    void scrollpanel::notify_control_removed(control &child, size_t index)
    {
        refresh_layout();
        container_control::notify_control_removed(child, index);
    }

    const array<uint64_t, 2u> &scrollpanel::get_content_extent_list() const
    {
        auto revision = get_runtime().get_revision(*this);

        if(extent_revision != revision)
        {
            array<uint64_t, 2u> extent{};

            auto get_end = [](uint64_t origin, uint64_t length)
            {
                return (origin > (numeric_limits<uint64_t>::max() - length)) ? numeric_limits<uint64_t>::max() : (origin + length);
            };

            for(const auto *child : get_control_list().get_item_list())
            {
                const auto &rectangle = child->get_rect();
                extent.front() = max(extent.front(), get_end(rectangle.left, rectangle.width));
                extent.back() = max(extent.back(), get_end(rectangle.top, rectangle.height));
            }

            content_extent = extent;
            extent_revision = revision;
        }

        return content_extent;
    }

    uint64_t scrollpanel::get_content_extent(bool horizontal) const
    {
        const auto &extent = get_content_extent_list();
        return horizontal ? extent.front() : extent.back();
    }

    uint64_t scrollpanel::get_viewport_extent(bool horizontal) const
    {
        auto rectangle = get_unclipped_rectangle(*this);
        uint64_t total = static_cast<uint64_t>(horizontal ? rectangle.width : rectangle.height);
        bool other_scrollbar = horizontal ? vertical_scrollbar_visible : horizontal_scrollbar_visible;
        uint64_t reserved = other_scrollbar ? static_cast<uint64_t>(render_style::SCROLLBAR_WIDTH) : 0u;
        return total - min(total, reserved);
    }

    uint64_t scrollpanel::get_maximum_offset(bool horizontal) const
    {
        uint64_t extent = get_content_extent(horizontal);
        uint64_t viewport = get_viewport_extent(horizontal);
        return extent - min(extent, viewport);
    }

    void scrollpanel::update_scroll_from_steps(int64_t steps)
    {
        uint64_t magnitude = (steps >= 0) ? static_cast<uint64_t>(steps) : static_cast<uint64_t>(-(steps + int64_t{1}) + int64_t{1});
        uint64_t delta = (magnitude > (numeric_limits<uint64_t>::max() / SCROLL_STEP)) ? numeric_limits<uint64_t>::max() : (magnitude * SCROLL_STEP);
        uint64_t maximum = get_maximum_offset(false);
        uint64_t current = min(vertical_scroll_offset, maximum);

        if(steps >= 0)
        {
            set_vertical_scroll_offset(current + min(delta, maximum - current));
        }
        else
        {
            set_vertical_scroll_offset(current - min(delta, current));
        }
    }

    bool scrollpanel::get_horizontal_scrollbar_visible() const
    {
        return horizontal_scrollbar_visible;
    }

    void scrollpanel::set_horizontal_scrollbar_visible(bool value)
    {
        auto retained_owner = get_retained_owner();
        bool previous = horizontal_scrollbar_visible;
        uint64_t previous_horizontal = horizontal_scroll_offset;
        uint64_t previous_vertical = vertical_scroll_offset;
        horizontal_scrollbar_visible = value;
        horizontal_scroll_offset = min(horizontal_scroll_offset, get_maximum_offset(true));
        vertical_scroll_offset = min(vertical_scroll_offset, get_maximum_offset(false));
        uint64_t next_horizontal = horizontal_scroll_offset;
        uint64_t next_vertical = vertical_scroll_offset;
        notify_property_changed(U"horizontal_scrollbar_visible", previous, value, &on_horizontal_scrollbar_visible_changed);

        if(previous_horizontal != next_horizontal)
        {
            notify_viewport_changed();
        }

        if(previous_vertical != next_vertical)
        {
            notify_viewport_changed();
        }
    }

    bool scrollpanel::get_vertical_scrollbar_visible() const
    {
        return vertical_scrollbar_visible;
    }

    void scrollpanel::set_vertical_scrollbar_visible(bool value)
    {
        auto retained_owner = get_retained_owner();
        bool previous = vertical_scrollbar_visible;
        uint64_t previous_horizontal = horizontal_scroll_offset;
        uint64_t previous_vertical = vertical_scroll_offset;
        vertical_scrollbar_visible = value;
        horizontal_scroll_offset = min(horizontal_scroll_offset, get_maximum_offset(true));
        vertical_scroll_offset = min(vertical_scroll_offset, get_maximum_offset(false));
        uint64_t next_horizontal = horizontal_scroll_offset;
        uint64_t next_vertical = vertical_scroll_offset;
        notify_property_changed(U"vertical_scrollbar_visible", previous, value, &on_vertical_scrollbar_visible_changed);

        if(previous_horizontal != next_horizontal)
        {
            notify_viewport_changed();
        }

        if(previous_vertical != next_vertical)
        {
            notify_viewport_changed();
        }
    }

    uint64_t scrollpanel::get_horizontal_scroll_offset() const
    {
        return horizontal_scroll_offset;
    }

    void scrollpanel::set_horizontal_scroll_offset(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = horizontal_scroll_offset;
        horizontal_scroll_offset = min(value, get_maximum_offset(true));

        if(previous != horizontal_scroll_offset)
        {
            notify_viewport_changed();
        }
    }

    uint64_t scrollpanel::get_vertical_scroll_offset() const
    {
        return vertical_scroll_offset;
    }

    void scrollpanel::set_vertical_scroll_offset(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = vertical_scroll_offset;
        vertical_scroll_offset = min(value, get_maximum_offset(false));

        if(previous != vertical_scroll_offset)
        {
            notify_viewport_changed();
        }
    }

    uint64_t scrollpanel::get_maximum_vertical_scroll_offset() const
    {
        return get_maximum_offset(false);
    }

    render_rectangle_t scrollpanel::get_viewport_rectangle(const render_rectangle_t &rectangle) const
    {
        double vertical_strip = vertical_scrollbar_visible ? render_style::SCROLLBAR_WIDTH : 0.0;
        double horizontal_strip = horizontal_scrollbar_visible ? render_style::SCROLLBAR_WIDTH : 0.0;
        return render_rectangle_t{rectangle.left, rectangle.top, max(0.0, rectangle.width - vertical_strip), max(0.0, rectangle.height - horizontal_strip)};
    }

    scrollpanel::geometry_t scrollpanel::calculate_geometry(const control &item)
    {
        vector<const control *> path;
        const control *current = &item;

        while(current != nullptr)
        {
            path.push_back(current);
            current = dynamic_cast<const control *>(current->get_parent());
        }

        reverse(path.begin(), path.end());
        auto root = dynamic_cast<const window *>(path.front()) ? path.front()->get_absolute_rectangle() : path.front()->get_rect();
        render_rectangle_t content{static_cast<double>(root.left), static_cast<double>(root.top), static_cast<double>(root.width), static_cast<double>(root.height)};
        render_rectangle_t clipped = content;

        auto intersect = [](const render_rectangle_t &first, const render_rectangle_t &second)
        {
            double left = max(first.left, second.left);
            double top = max(first.top, second.top);
            double right = min(first.left + first.width, second.left + second.width);
            double bottom = min(first.top + first.height, second.top + second.height);
            return render_rectangle_t{left, top, max(0.0, right - left), max(0.0, bottom - top)};
        };

        for(size_t index = size_t{1u};index < path.size();index++)
        {
            const auto *parent = dynamic_cast<const container_control *>(path[index - size_t{1u}]);
            const auto &child = *path[index];
            render_rectangle_t parent_content = content;

            if(auto panel = dynamic_cast<const scrollpanel *>(parent))
            {
                const auto &local = child.get_rect();
                uint64_t horizontal_offset = 0u;
                uint64_t vertical_offset = 0u;

                if((panel->horizontal_scroll_offset != 0u) || (panel->vertical_scroll_offset != 0u))
                {
                    const auto &extent = panel->get_content_extent_list();
                    uint64_t width = static_cast<uint64_t>(parent_content.width);
                    uint64_t height = static_cast<uint64_t>(parent_content.height);
                    uint64_t bar = static_cast<uint64_t>(render_style::SCROLLBAR_WIDTH);
                    uint64_t viewport_width = width - (panel->vertical_scrollbar_visible ? min(width, bar) : uint64_t{0u});
                    uint64_t viewport_height = height - (panel->horizontal_scrollbar_visible ? min(height, bar) : uint64_t{0u});
                    horizontal_offset = min(panel->horizontal_scroll_offset, extent.front() - min(extent.front(), viewport_width));
                    vertical_offset = min(panel->vertical_scroll_offset, extent.back() - min(extent.back(), viewport_height));
                }

                content = render_rectangle_t{parent_content.left + (static_cast<double>(local.left) - static_cast<double>(horizontal_offset)), parent_content.top + (static_cast<double>(local.top) - static_cast<double>(vertical_offset)), static_cast<double>(local.width), static_cast<double>(local.height)};
                clipped = intersect(clipped, panel->get_viewport_rectangle(parent_content));
            }
            else if(parent != nullptr)
            {
                rectangle_t local_parent{0u, 0u, static_cast<uint64_t>(parent_content.width), static_cast<uint64_t>(parent_content.height)};
                auto managed = control_access::get_managed_control_rectangle(*parent, child, local_parent);

                if(managed)
                {
                    content = render_rectangle_t{parent_content.left + static_cast<double>(managed->left), parent_content.top + static_cast<double>(managed->top), static_cast<double>(managed->width), static_cast<double>(managed->height)};
                }
                else
                {
                    const auto &local = child.get_rect();
                    content = render_rectangle_t{parent_content.left + static_cast<double>(local.left), parent_content.top + static_cast<double>(local.top), static_cast<double>(local.width), static_cast<double>(local.height)};
                }
            }

            clipped = intersect(clipped, content);
        }

        return geometry_t{content, clipped};
    }

    render_rectangle_t scrollpanel::get_unclipped_rectangle(const control &item)
    {
        return calculate_geometry(item).content;
    }

    rectangle_t scrollpanel::get_clipped_rectangle(const control &item)
    {
        auto rectangle = calculate_geometry(item).clipped;

        if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
        {
            return rectangle_t{0u, 0u, 0u, 0u};
        }

        return rectangle_t{convert_to_coordinate(rectangle.left), convert_to_coordinate(rectangle.top), convert_to_coordinate(rectangle.width), convert_to_coordinate(rectangle.height)};
    }

    render_rectangle_t scrollpanel::get_scrollbar_track_rectangle(bool vertical, const render_rectangle_t &rectangle) const
    {
        auto viewport = get_viewport_rectangle(rectangle);

        if(vertical)
        {
            return render_rectangle_t{viewport.left + viewport.width, viewport.top, max(0.0, rectangle.width - viewport.width), viewport.height};
        }

        return render_rectangle_t{viewport.left, viewport.top + viewport.height, viewport.width, max(0.0, rectangle.height - viewport.height)};
    }

    render_rectangle_t scrollpanel::get_scrollbar_thumb_rectangle(bool vertical, const render_rectangle_t &track) const
    {
        double track_length = vertical ? track.height : track.width;
        uint64_t extent = get_content_extent(!vertical);
        double ratio = (extent == 0u) ? 1.0 : min(1.0, track_length / static_cast<double>(extent));
        double thumb_length = min(track_length, max(render_style::SCROLLBAR_MINIMUM_THUMB_SIZE, track_length * ratio));
        uint64_t maximum = get_maximum_offset(!vertical);
        uint64_t offset = vertical ? vertical_scroll_offset : horizontal_scroll_offset;
        double progress = (maximum == 0u) ? 0.0 : (static_cast<double>(min(offset, maximum)) / static_cast<double>(maximum));

        if(vertical)
        {
            return render_rectangle_t{track.left, track.top + ((track.height - thumb_length) * progress), track.width, thumb_length};
        }

        return render_rectangle_t{track.left + ((track.width - thumb_length) * progress), track.top, thumb_length, track.height};
    }

    void scrollpanel::update_scrollbar_drag(double coordinate)
    {
        if((drag_axis == drag_axis_t::none) || !isfinite(coordinate))
        {
            return;
        }

        bool vertical = drag_axis == drag_axis_t::vertical;
        auto rectangle = get_unclipped_rectangle(*this);
        auto track = get_scrollbar_track_rectangle(vertical, rectangle);
        auto thumb = get_scrollbar_thumb_rectangle(vertical, track);
        double travel = vertical ? (track.height - thumb.height) : (track.width - thumb.width);
        uint64_t maximum = get_maximum_offset(!vertical);

        if((travel <= 0.0) || (maximum == 0u))
        {
            return;
        }

        double progress = (static_cast<double>(drag_offset_start) / static_cast<double>(maximum)) + ((coordinate - drag_pointer_start) / travel);
        double target = round(clamp(progress, 0.0, 1.0) * static_cast<double>(maximum));
        uint64_t offset = (target >= static_cast<double>(maximum)) ? maximum : static_cast<uint64_t>(target);

        if(vertical)
        {
            set_vertical_scroll_offset(offset);
        }
        else
        {
            set_horizontal_scroll_offset(offset);
        }
    }

    optional<rectangle_t> scrollpanel::get_managed_control_rectangle(const control &child, const rectangle_t &) const
    {
        if(!get_control_list().contains(child))
        {
            return {};
        }

        return get_clipped_rectangle(child);
    }

    void scrollpanel::process_input(control_input_event_args_t &event)
    {
        container_control::process_input(event);

        if(((event.type == control_input_type_t::scroll) && get_enabled()) && vertical_scrollbar_visible)
        {
            update_scroll_from_steps(event.steps);
            return;
        }

        if(event.type == control_input_type_t::pointer_up)
        {
            if((drag_axis != drag_axis_t::none) && (event.hand == drag_hand))
            {
                drag_axis = drag_axis_t::none;
                invalidate();
            }

            return;
        }

        if((!get_enabled() || !get_visible()) || ((event.type != control_input_type_t::pointer_down) && (event.type != control_input_type_t::pointer_move)))
        {
            return;
        }

        double left = event.left;
        double top = event.top;

        if(!isfinite(left) || !isfinite(top))
        {
            return;
        }

        if(event.type == control_input_type_t::pointer_move)
        {
            if(event.hand == drag_hand)
            {
                update_scrollbar_drag((drag_axis == drag_axis_t::vertical) ? top : left);
            }

            return;
        }

        if(drag_axis != drag_axis_t::none)
        {
            return;
        }

        auto rectangle = get_unclipped_rectangle(*this);

        for(bool vertical : {true, false})
        {
            if(vertical ? !vertical_scrollbar_visible : !horizontal_scrollbar_visible)
            {
                continue;
            }

            auto track = get_scrollbar_track_rectangle(vertical, rectangle);

            if(((left < track.left) || (left >= (track.left + track.width))) || ((top < track.top) || (top >= (track.top + track.height))))
            {
                continue;
            }

            auto thumb = get_scrollbar_thumb_rectangle(vertical, track);
            double coordinate = vertical ? top : left;
            double thumb_start = vertical ? thumb.top : thumb.left;
            double thumb_length = vertical ? thumb.height : thumb.width;
            double track_start = vertical ? track.top : track.left;
            double track_length = vertical ? track.height : track.width;
            double travel = track_length - thumb_length;
            uint64_t maximum = get_maximum_offset(!vertical);

            if(((coordinate < thumb_start) || (coordinate >= (thumb_start + thumb_length))) && (travel > 0.0))
            {
                double progress = clamp(((coordinate - track_start) - (thumb_length * 0.5)) / travel, 0.0, 1.0);
                double target = round(progress * static_cast<double>(maximum));
                uint64_t offset = (target >= static_cast<double>(maximum)) ? maximum : static_cast<uint64_t>(target);

                if(vertical)
                {
                    set_vertical_scroll_offset(offset);
                }
                else
                {
                    set_horizontal_scroll_offset(offset);
                }
            }

            drag_axis = vertical ? drag_axis_t::vertical : drag_axis_t::horizontal;
            drag_hand = event.hand;
            drag_pointer_start = coordinate;
            drag_offset_start = vertical ? vertical_scroll_offset : horizontal_scroll_offset;
            invalidate();
            return;
        }
    }

    void scrollpanel::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
    }

    void scrollpanel::render_overlay(render_context &context) const
    {
        auto rectangle = get_unclipped_rectangle(*this);
        auto visible_rectangle = get_clipped_rectangle(*this);
        context.push_clip(render_rectangle_t{static_cast<double>(visible_rectangle.left), static_cast<double>(visible_rectangle.top), static_cast<double>(visible_rectangle.width), static_cast<double>(visible_rectangle.height)});

        if(vertical_scrollbar_visible && (rectangle.width > 0.0))
        {
            auto track = get_scrollbar_track_rectangle(true, rectangle);
            auto thumb = get_scrollbar_thumb_rectangle(true, track);
            context.fill(track, render_style::SCROLLBAR_TRACK_COLOR);
            context.fill(thumb, (drag_axis == drag_axis_t::vertical) ? render_style::FOCUSED_OUTLINE_COLOR : render_style::SCROLLBAR_THUMB_COLOR);
        }

        if(horizontal_scrollbar_visible && (rectangle.height > 0.0))
        {
            auto track = get_scrollbar_track_rectangle(false, rectangle);
            auto thumb = get_scrollbar_thumb_rectangle(false, track);
            context.fill(track, render_style::SCROLLBAR_TRACK_COLOR);
            context.fill(thumb, (drag_axis == drag_axis_t::horizontal) ? render_style::FOCUSED_OUTLINE_COLOR : render_style::SCROLLBAR_THUMB_COLOR);
        }

        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
        context.pop_clip();
    }

    void scrollpanel::refresh_layout()
    {
        extent_revision.reset();
        auto retained_owner = get_retained_owner();
        container_control::refresh_layout();
        drag_axis = drag_axis_t::none;
        uint64_t previous_horizontal = horizontal_scroll_offset;
        uint64_t previous_vertical = vertical_scroll_offset;
        horizontal_scroll_offset = min(horizontal_scroll_offset, get_maximum_offset(true));
        vertical_scroll_offset = min(vertical_scroll_offset, get_maximum_offset(false));
        uint64_t next_horizontal = horizontal_scroll_offset;
        uint64_t next_vertical = vertical_scroll_offset;

        if(previous_horizontal != next_horizontal)
        {
            notify_viewport_changed();
        }

        if(previous_vertical != next_vertical)
        {
            notify_viewport_changed();
        }
    }

    void scrollpanel::set_visible(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(!value)
        {
            drag_axis = drag_axis_t::none;
        }

        container_control::set_visible(value);
    }

    void scrollpanel::set_enabled(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(!value)
        {
            drag_axis = drag_axis_t::none;
        }

        container_control::set_enabled(value);
    }
}