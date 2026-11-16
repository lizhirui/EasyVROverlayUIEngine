#include "splitter.h"
#include "core/ui_runtime.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace easyvrui
{
    using namespace std;

    splitter::splitter(const u32string &name) : container_control(name, U"splitter")
    {
    }

    const u32string &splitter::get_orientation() const
    {
        return orientation;
    }

    void splitter::set_orientation(const u32string &value)
    {
        REQUIRE((value == ORIENTATION_VERTICAL) || (value == ORIENTATION_HORIZONTAL), error_key_t::property_type_mismatch, "orientation");
        auto retained_owner = get_retained_owner();
        property_value previous = orientation;
        orientation = value;
        notify_property_changed(U"orientation", previous, orientation, &on_orientation_changed);
    }

    double splitter::get_split_position() const
    {
        return split_position;
    }

    void splitter::set_split_position(double value)
    {
        REQUIRE((isfinite(value) && (value >= 0.0)) && (value <= 1.0), error_key_t::property_type_mismatch, "split_position");
        auto retained_owner = get_retained_owner();
        property_value previous = split_position;
        split_position = value;
        notify_property_changed(U"split_position", previous, split_position, &on_split_position_changed);
    }

    uint64_t splitter::get_first_extent(uint64_t total) const
    {
        uint64_t available = total - min(total, DIVIDER_WIDTH);
        return static_cast<uint64_t>(round(static_cast<double>(available) * split_position));
    }

    render_rectangle_t splitter::get_divider_rectangle(const render_rectangle_t &rectangle) const
    {
        bool vertical = orientation == ORIENTATION_VERTICAL;
        uint64_t total = vertical ? get_rect().width : get_rect().height;
        double first = static_cast<double>(get_first_extent(total));
        double divider = min(static_cast<double>(total), static_cast<double>(DIVIDER_WIDTH));
        return vertical ? render_rectangle_t{rectangle.left + first, rectangle.top, divider, rectangle.height} : render_rectangle_t{rectangle.left, rectangle.top + first, rectangle.width, divider};
    }

    void splitter::update_split_from_pointer(double left, double top)
    {
        auto rectangle = get_runtime().get_absolute_rect(*this);
        bool vertical = orientation == ORIENTATION_VERTICAL;
        uint64_t total = vertical ? rectangle.width : rectangle.height;
        uint64_t available = total - min(total, DIVIDER_WIDTH);

        if(available == 0u)
        {
            return;
        }

        double coordinate = vertical ? (left - static_cast<double>(rectangle.left)) : (top - static_cast<double>(rectangle.top));
        double centered = coordinate - (static_cast<double>(DIVIDER_WIDTH) * 0.5);
        set_split_position(clamp(centered / static_cast<double>(available), 0.0, 1.0));
    }

    void splitter::end_drag()
    {
        if(!dragging)
        {
            return;
        }

        dragging = false;
        active_hand.clear();
        event_data_t event{*this, {}, U"split_end"};
        on_split_end.call(*this, event);
        invalidate();
    }

    optional<rectangle_t> splitter::get_managed_control_rectangle(const control &child, const rectangle_t &rectangle) const
    {
        if(!get_control_list().contains(child))
        {
            return {};
        }

        bool vertical = orientation == ORIENTATION_VERTICAL;
        uint64_t total = vertical ? rectangle.width : rectangle.height;
        uint64_t first = get_first_extent(total);
        uint64_t divider = min(total, DIVIDER_WIDTH);
        uint64_t second = (total - first) - divider;

        if(get_control_list().get_index(child) == size_t{0u})
        {
            return vertical ? rectangle_t{rectangle.left, rectangle.top, first, rectangle.height} : rectangle_t{rectangle.left, rectangle.top, rectangle.width, first};
        }

        return vertical ? rectangle_t{(rectangle.left + first) + divider, rectangle.top, second, rectangle.height} : rectangle_t{rectangle.left, (rectangle.top + first) + divider, rectangle.width, second};
    }

    void splitter::validate_control(const control &) const
    {
        REQUIRE(get_control_list().get_size() < PANE_COUNT, error_key_t::operation_failed);
    }

    void splitter::process_input(event_data_t &event)
    {
        container_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            end_drag();
            return;
        }

        auto hand = event.data.contains(U"pointer") ? event.data.get_property<u32string>(U"pointer") : u32string{};

        if(event.name == U"pointer_up")
        {
            if(dragging && (hand == active_hand))
            {
                end_drag();
            }

            return;
        }

        if((event.name != U"pointer_down") && (event.name != U"pointer_move"))
        {
            return;
        }

        if(dragging && ((hand != active_hand) || (event.name == U"pointer_down")))
        {
            return;
        }

        double left = event.data.get_property<double>(U"left");
        double top = event.data.get_property<double>(U"top");

        if(event.name == U"pointer_down")
        {
            auto rectangle = get_runtime().get_absolute_rect(*this);
            auto divider = get_divider_rectangle(render_rectangle_t{static_cast<double>(rectangle.left), static_cast<double>(rectangle.top), static_cast<double>(rectangle.width), static_cast<double>(rectangle.height)});

            if(((left >= divider.left) && (left < (divider.left + divider.width))) && ((top >= divider.top) && (top < (divider.top + divider.height))))
            {
                dragging = true;
                active_hand = hand;
                event_data_t start{*this, {}, U"split_start"};
                on_split_start.call(*this, start);
                invalidate();
            }
        }
        else if(dragging)
        {
            update_split_from_pointer(left, top);
        }
    }

    void splitter::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        auto divider = get_divider_rectangle(rectangle);
        bool hover = get_enabled() && context.is_hovered(*this, divider);
        context.fill(divider, (dragging || hover) ? render_style::FOCUSED_OUTLINE_COLOR : render_style::NORMAL_OUTLINE_COLOR);
    }
}