#include "tabcontrol.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include "tabpage.h"
#include "scrollpanel.h"
#include "common/keyboard_key.h"
#include "common/value.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <memory>

namespace easyvrui
{
    using namespace std;

    tabcontrol::tabcontrol(const u32string &name) : container_control(name, U"tabcontrol"), page_list(*this)
    {
        set_background_color(render_style::WINDOW_BACKGROUND_COLOR);
    }

    double tabcontrol::get_tab_extent(size_t index) const
    {
        const auto &text = page_list[index].get_text();

        if((index < tab_extent_cache.size()) && ((index < tab_text_cache.size()) && (tab_text_cache[index] == text)))
        {
            return tab_extent_cache[index];
        }

        double estimate = static_cast<double>(tab_font.size) * static_cast<double>(text.size());
        return max(TAB_MINIMUM_EXTENT, (estimate + (TAB_TEXT_PADDING * 2.0)) + (page_close_button_visible ? TAB_CLOSE_BUTTON_EXTENT : 0.0));
    }

    double tabcontrol::get_tab_view_extent(double extent) const
    {
        double total = 0.0;

        for(size_t index = 0u;index < page_list.get_size();index++)
        {
            total += get_tab_extent(index);

            if(total > extent)
            {
                return max(0.0, extent - (get_scroll_button_extent(extent) * 2.0));
            }
        }

        return extent;
    }

    double tabcontrol::get_scroll_button_extent(double extent) const
    {
        return min(TAB_SCROLL_BUTTON_EXTENT, max(0.0, extent * 0.5));
    }

    optional<double> tabcontrol::get_header_offset(double left, double top, const rectangle_t &rectangle) const
    {
        double origin_left = static_cast<double>(rectangle.left);
        double origin_top = static_cast<double>(rectangle.top);
        double width = static_cast<double>(rectangle.width);
        double height = static_cast<double>(rectangle.height);
        double size = static_cast<double>(tab_size);
        bool vertical = (tab_position == tab_position_t::left) || (tab_position == tab_position_t::right);
        bool in_strip = vertical ? (((tab_position == tab_position_t::left) ? ((left >= origin_left) && (left < (origin_left + size))) : ((left >= ((origin_left + width) - size)) && (left < (origin_left + width)))) && ((top >= origin_top) && (top < (origin_top + height)))) : (((tab_position == tab_position_t::top) ? ((top >= origin_top) && (top < (origin_top + size))) : ((top >= ((origin_top + height) - size)) && (top < (origin_top + height)))) && ((left >= origin_left) && (left < (origin_left + width))));

        if(!in_strip)
        {
            return {};
        }

        return vertical ? (top - origin_top) : (left - origin_left);
    }

    size_t tabcontrol::get_focus_target_at(double left, double top, const rectangle_t &rectangle) const
    {
        auto offset = get_header_offset(left, top, rectangle);
        double extent = static_cast<double>(((tab_position == tab_position_t::left) || (tab_position == tab_position_t::right)) ? rectangle.height : rectangle.width);
        double view_extent = get_tab_view_extent(extent);

        if((!offset || (view_extent >= extent)) || ((*offset) < view_extent))
        {
            return FOCUS_TARGET_HEADER;
        }

        return ((*offset) < (view_extent + get_scroll_button_extent(extent))) ? FOCUS_TARGET_PREVIOUS : FOCUS_TARGET_NEXT;
    }

    optional<size_t> tabcontrol::get_close_index_at(double left, double top, const rectangle_t &rectangle) const
    {
        if(!page_close_button_visible)
        {
            return {};
        }

        auto offset = get_header_offset(left, top, rectangle);
        bool vertical = (tab_position == tab_position_t::left) || (tab_position == tab_position_t::right);
        double extent = static_cast<double>(vertical ? rectangle.height : rectangle.width);
        double view_extent = get_tab_view_extent(extent);

        if(!offset || ((*offset) >= view_extent))
        {
            return {};
        }

        double position = 0.0;

        for(size_t index = first_visible_index;index < page_list.get_size();index++)
        {
            double start = position;
            position += get_tab_extent(index);

            if((*offset) < position)
            {
                if((*offset) >= max(start, min(position, view_extent) - TAB_CLOSE_BUTTON_EXTENT))
                {
                    return index;
                }

                return {};
            }
        }

        return {};
    }

    void tabcontrol::request_page_close(size_t index)
    {
        auto retained_owner = get_retained_owner();

        if(!page_close_button_visible || (index >= page_list.get_size()))
        {
            return;
        }

        tabpage &page = page_list.get_page(index);
        auto retained_page = page.weak_from_this().lock();
        tabpage_event_args_t event{{}, &page, index};
        on_page_close.call(*this, event);
    }

    bool tabcontrol::get_page_close_button_visible() const
    {
        return page_close_button_visible;
    }

    void tabcontrol::set_page_close_button_visible(bool value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = page_close_button_visible;
        page_close_button_visible = value;
        tab_extent_cache.clear();
        tab_text_cache.clear();
        ensure_selected_visible();
        notify_property_changed(U"page_close_button_visible", previous, page_close_button_visible, &on_page_close_button_visible_changed);
    }

    void tabcontrol::scroll_header(int32_t direction)
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double extent = ((tab_position == tab_position_t::left) || (tab_position == tab_position_t::right)) ? rectangle.height : rectangle.width;
        double view_extent = get_tab_view_extent(extent);

        if(view_extent >= extent)
        {
            first_visible_index = 0u;
            return;
        }

        if(direction < 0)
        {
            if(first_visible_index > 0u)
            {
                first_visible_index--;
                invalidate();
            }

            return;
        }

        double remaining = 0.0;

        for(size_t index = first_visible_index;index < page_list.get_size();index++)
        {
            remaining += get_tab_extent(index);
        }

        if((remaining > view_extent) && ((first_visible_index + size_t{1u}) < page_list.get_size()))
        {
            first_visible_index++;
            invalidate();
        }
    }

    void tabcontrol::ensure_selected_visible()
    {
        if(selected_index < 0)
        {
            return;
        }

        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double extent = ((tab_position == tab_position_t::left) || (tab_position == tab_position_t::right)) ? rectangle.height : rectangle.width;
        double view_extent = get_tab_view_extent(extent);

        if(view_extent >= extent)
        {
            first_visible_index = 0u;
            return;
        }

        size_t selected = static_cast<size_t>(selected_index);
        first_visible_index = min(first_visible_index, selected);
        double used = 0.0;

        for(size_t index = first_visible_index;index <= selected;index++)
        {
            used += get_tab_extent(index);
        }

        while((used > view_extent) && (first_visible_index < selected))
        {
            used -= get_tab_extent(first_visible_index);
            first_visible_index++;
        }
    }

    bool tabcontrol::is_focusable() const
    {
        return !page_list.is_empty();
    }

    size_t tabcontrol::get_focus_target_count() const
    {
        if(page_list.is_empty())
        {
            return 0u;
        }

        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        double extent = ((tab_position == tab_position_t::left) || (tab_position == tab_position_t::right)) ? rectangle.height : rectangle.width;
        return (get_tab_view_extent(extent) < extent) ? FOCUS_TARGET_COUNT : size_t{1u};
    }

    size_t tabcontrol::get_focus_target_index() const
    {
        size_t index = container_control::get_focus_target_index();
        return (index < get_focus_target_count()) ? index : FOCUS_TARGET_HEADER;
    }

    size_t tabcontrol::get_focus_target_at(double left, double top) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        rectangle_t local{0u, 0u, static_cast<uint64_t>(rectangle.width), static_cast<uint64_t>(rectangle.height)};
        return get_focus_target_at(left - rectangle.left, top - rectangle.top, local);
    }

    void tabcontrol::handle_page_inserted(size_t index)
    {
        auto retained_owner = get_retained_owner();

        if(index <= first_visible_index)
        {
            first_visible_index++;
        }

        if(selected_index == NO_SELECTION_INDEX)
        {
            selected_index = 0;
        }
        else if(index <= static_cast<size_t>(selected_index))
        {
            selected_index++;
        }

        first_visible_index = min(first_visible_index, page_list.get_size() - size_t{1u});
        tab_extent_cache.clear();
        tab_text_cache.clear();
    }

    void tabcontrol::handle_page_removed(size_t index, size_t page_count)
    {
        auto retained_owner = get_retained_owner();
        first_visible_index -= min(first_visible_index, (index < first_visible_index) ? size_t{1u} : size_t{0u});
        first_visible_index = (page_count == 0u) ? size_t{0u} : min(first_visible_index, page_count - size_t{1u});
        tab_extent_cache.clear();
        tab_text_cache.clear();

        if(page_count == 0u)
        {
            selected_index = NO_SELECTION_INDEX;
        }
        else if(selected_index == NO_SELECTION_INDEX)
        {
            return;
        }
        else if(index < static_cast<size_t>(selected_index))
        {
            selected_index--;
        }
        else if(index == static_cast<size_t>(selected_index))
        {
            selected_index = static_cast<int64_t>(min(index, page_count - size_t{1u}));
        }
    }

    void tabcontrol::notify_page_text_changed(tabpage &page)
    {
        auto retained = get_retained_owner();
        auto retained_page = page.weak_from_this().lock();
        size_t index = page_list.get_index(page);
        refresh_layout();
        invalidate();
        tabpage_event_args_t event{{}, &page, index};
        on_page_text_changed.call(*this, event);
    }

    void tabcontrol::handle_page_list_cleared()
    {
        auto retained_owner = get_retained_owner();
        selected_index = NO_SELECTION_INDEX;
        first_visible_index = 0u;
        tab_extent_cache.clear();
        tab_text_cache.clear();
    }

    int64_t tabcontrol::get_selected_index() const
    {
        return selected_index;
    }

    void tabcontrol::set_selected_index(int64_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE((value >= NO_SELECTION_INDEX) && (value < static_cast<int64_t>(page_list.get_size())), error_key_t::selected_tab_index_out_of_range);
        int64_t previous = selected_index;
        selected_index = value;
        ensure_selected_visible();
        notify_selected_index(previous);
    }

    tabpage *tabcontrol::get_selected_page() const
    {
        return (selected_index == NO_SELECTION_INDEX) ? nullptr : &page_list.get_page(static_cast<size_t>(selected_index));
    }

    tab_position_t tabcontrol::get_tab_position() const
    {
        return tab_position;
    }

    void tabcontrol::set_tab_position(tab_position_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = tab_position;
        REQUIRE((((value == tab_position_t::top) || (value == tab_position_t::bottom)) || (value == tab_position_t::left)) || (value == tab_position_t::right), error_key_t::property_type_mismatch, "tab_position");
        tab_position = value;
        ensure_selected_visible();
        refresh_layout();
        notify_property_changed(U"tab_position", previous, tab_position, &on_tab_position_changed);
    }

    uint64_t tabcontrol::get_tab_size() const
    {
        return tab_size;
    }

    void tabcontrol::set_tab_size(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = tab_size;
        REQUIRE(value > 0u, error_key_t::positive_tab_size_required);

        if(tab_size == value)
        {
            return;
        }

        tab_size = value;
        refresh_layout();
        notify_property_changed(U"tab_size", previous, tab_size, &on_tab_size_changed);
    }

    const font_t &tabcontrol::get_tab_font() const
    {
        return tab_font;
    }

    void tabcontrol::set_tab_font(const font_t &value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = tab_font;
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::tab_font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::tab_font_size_invalid);
        tab_font = value;
        tab_extent_cache.clear();
        tab_text_cache.clear();
        ensure_selected_visible();
        refresh_layout();
        notify_property_changed(U"tab_font", previous, tab_font, &on_tab_font_changed);
    }

    uint32_t tabcontrol::get_tab_foreground_color() const
    {
        return tab_foreground_color;
    }

    void tabcontrol::set_tab_foreground_color(uint32_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = tab_foreground_color;
        tab_foreground_color = value;
        notify_property_changed(U"tab_foreground_color", previous, tab_foreground_color, &on_tab_foreground_color_changed);
    }

    uint32_t tabcontrol::get_tab_background_color() const
    {
        return tab_background_color;
    }

    void tabcontrol::set_tab_background_color(uint32_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = tab_background_color;
        tab_background_color = value;
        notify_property_changed(U"tab_background_color", previous, tab_background_color, &on_tab_background_color_changed);
    }

    uint32_t tabcontrol::get_selected_tab_foreground_color() const
    {
        return selected_tab_foreground_color;
    }

    void tabcontrol::set_selected_tab_foreground_color(uint32_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = selected_tab_foreground_color;
        selected_tab_foreground_color = value;
        notify_property_changed(U"selected_tab_foreground_color", previous, selected_tab_foreground_color, &on_selected_tab_foreground_color_changed);
    }

    uint32_t tabcontrol::get_selected_tab_background_color() const
    {
        return selected_tab_background_color;
    }

    void tabcontrol::set_selected_tab_background_color(uint32_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = selected_tab_background_color;
        selected_tab_background_color = value;
        notify_property_changed(U"selected_tab_background_color", previous, selected_tab_background_color, &on_selected_tab_background_color_changed);
    }

    tabpage_collection &tabcontrol::get_page_list()
    {
        return page_list;
    }

    const tabpage_collection &tabcontrol::get_page_list() const
    {
        return page_list;
    }

    tabpage_collection &tabcontrol::get_control_list()
    {
        return page_list;
    }

    const tabpage_collection &tabcontrol::get_control_list() const
    {
        return page_list;
    }

    vector<control *> tabcontrol::get_active_control_list() const
    {
        auto selected = get_selected_page();
        return (selected == nullptr) ? vector<control *>{} : vector<control *>{selected};
    }

    void tabcontrol::validate_control(const control &item) const
    {
        REQUIRE(dynamic_cast<const tabpage *>(&item) != nullptr, error_key_t::tabpage_required);
        container_control::validate_control(item);
    }

    bool tabcontrol::is_control_active(const control &item) const
    {
        return page_list.contains(item) && (get_selected_page() == &item);
    }

    optional<rectangle_t> tabcontrol::get_managed_control_rectangle(const control &item, const rectangle_t &rectangle) const
    {
        if(!page_list.contains(item))
        {
            return {};
        }

        rectangle_t result = rectangle;

        switch(get_tab_position())
        {
            case tab_position_t::top:
            {
                result.top += min(tab_size, numeric_limits<uint64_t>::max() - result.top);
                result.height = (result.height > tab_size) ? (result.height - tab_size) : uint64_t{0u};
                break;
            }

            case tab_position_t::bottom:
            {
                result.height = (result.height > tab_size) ? (result.height - tab_size) : uint64_t{0u};
                break;
            }

            case tab_position_t::left:
            {
                result.left += min(tab_size, numeric_limits<uint64_t>::max() - result.left);
                result.width = (result.width > tab_size) ? (result.width - tab_size) : uint64_t{0u};
                break;
            }

            case tab_position_t::right:
            {
                result.width = (result.width > tab_size) ? (result.width - tab_size) : uint64_t{0u};
                break;
            }
        }

        return result;
    }

    optional<int64_t> tabcontrol::get_header_index_at(double left, double top) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
        return get_selection_index_at(left, top, rectangle_t{0u, 0u, static_cast<uint64_t>(rectangle.width), static_cast<uint64_t>(rectangle.height)});
    }

    optional<int64_t> tabcontrol::get_selection_index_at(double left, double top, const rectangle_t &rectangle) const
    {
        if(page_list.is_empty() || get_close_index_at(left, top, rectangle))
        {
            return {};
        }

        auto offset = get_header_offset(left, top, rectangle);

        if(!offset)
        {
            return {};
        }

        double extent = static_cast<double>(((tab_position == tab_position_t::left) || (tab_position == tab_position_t::right)) ? rectangle.height : rectangle.width);
        double view_extent = get_tab_view_extent(extent);

        if((*offset) >= view_extent)
        {
            return {};
        }

        double position = 0.0;

        for(size_t index = first_visible_index;index < page_list.get_size();index++)
        {
            position += get_tab_extent(index);

            if((*offset) < position)
            {
                return static_cast<int64_t>(index);
            }
        }

        return {};
    }

    void tabcontrol::process_input(control_input_event_args_t &event)
    {
        container_control::process_input(event);

        if(!get_enabled() || !get_visible())
        {
            return;
        }

        if(((event.type == control_input_type_t::click) && event.has_local_position) && event.has_local_position)
        {
            auto rectangle = scrollpanel::get_unclipped_rectangle(*this);
            rectangle_t local{0u, 0u, static_cast<uint64_t>(rectangle.width), static_cast<uint64_t>(rectangle.height)};
            double left = event.x;
            double top = event.y;

            if(auto index = get_close_index_at(left, top, local))
            {
                request_page_close(*index);
                event.handled = true;
                return;
            }

            size_t target = get_focus_target_at(event.x, event.y, local);

            if(target != FOCUS_TARGET_HEADER)
            {
                scroll_header((target == FOCUS_TARGET_PREVIOUS) ? -1 : 1);
            }
        }
        else if((event.type == control_input_type_t::key_down) && !event.key.empty())
        {
            auto key = parse_keyboard_key(event.key);

            if((page_close_button_visible && (selected_index >= 0)) && (key == keyboard_key_t::delete_key))
            {
                request_page_close(static_cast<size_t>(selected_index));
                event.handled = true;
            }
            else if((get_focus_target_index() != FOCUS_TARGET_HEADER) && ((key == keyboard_key_t::enter) || (key == keyboard_key_t::space)))
            {
                scroll_header((get_focus_target_index() == FOCUS_TARGET_PREVIOUS) ? -1 : 1);
            }
            else if((get_focus_target_index() == FOCUS_TARGET_HEADER) && ((key == keyboard_key_t::left) || (key == keyboard_key_t::right)))
            {
                int64_t next = selected_index + ((key == keyboard_key_t::left) ? int64_t{-1} : int64_t{1});

                if((next >= 0) && (next < static_cast<int64_t>(page_list.get_size())))
                {
                    set_selected_index(next);
                }
            }
        }
    }

    void tabcontrol::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        size_t count = page_list.get_size();
        bool focus = context.is_focused(*this);

        if(count > 0u)
        {
            bool vertical = (get_tab_position() == tab_position_t::left) || (get_tab_position() == tab_position_t::right);
            double extent = vertical ? rectangle.height : rectangle.width;
            double tab_extent = static_cast<double>(get_tab_size());
            size_t cached_count = tab_extent_cache.size();
            tab_extent_cache.resize(count);
            tab_text_cache.resize(count);

            for(size_t index = 0u;index < count;index++)
            {
                const auto &text = page_list[index].get_text();

                if((index >= cached_count) || (tab_text_cache[index] != text))
                {
                    double width = context.measure(text, get_tab_font());
                    tab_text_cache[index] = text;
                    tab_extent_cache[index] = max(TAB_MINIMUM_EXTENT, (max(0.0, width) + (TAB_TEXT_PADDING * 2.0)) + (page_close_button_visible ? TAB_CLOSE_BUTTON_EXTENT : 0.0));
                }
            }

            double view_extent = get_tab_view_extent(extent);
            bool overflow = view_extent < extent;
            first_visible_index = overflow ? min(first_visible_index, count - size_t{1u}) : size_t{0u};
            render_rectangle_t viewport = vertical ? render_rectangle_t{(get_tab_position() == tab_position_t::left) ? rectangle.left : ((rectangle.left + rectangle.width) - tab_extent), rectangle.top, tab_extent, view_extent} : render_rectangle_t{rectangle.left, (get_tab_position() == tab_position_t::top) ? rectangle.top : ((rectangle.top + rectangle.height) - tab_extent), view_extent, tab_extent};
            context.push_clip(viewport);
            double offset = 0.0;

            for(size_t index = first_visible_index;(index < count) && (offset < view_extent);index++)
            {
                double item_extent = get_tab_extent(index);
                render_rectangle_t header;

                if(get_tab_position() == tab_position_t::top)
                {
                    header = render_rectangle_t{rectangle.left + offset, rectangle.top, item_extent, tab_extent};
                }
                else if(get_tab_position() == tab_position_t::bottom)
                {
                    header = render_rectangle_t{rectangle.left + offset, (rectangle.top + rectangle.height) - tab_extent, item_extent, tab_extent};
                }
                else if(get_tab_position() == tab_position_t::left)
                {
                    header = render_rectangle_t{rectangle.left, rectangle.top + offset, tab_extent, item_extent};
                }
                else
                {
                    header = render_rectangle_t{(rectangle.left + rectangle.width) - tab_extent, rectangle.top + offset, tab_extent, item_extent};
                }

                bool selected = get_selected_index() == static_cast<int64_t>(index);
                context.fill(header, selected ? get_selected_tab_background_color() : get_tab_background_color());
                render_rectangle_t visible_header = vertical ? render_rectangle_t{header.left, header.top, header.width, min(header.height, max(0.0, view_extent - offset))} : render_rectangle_t{header.left, header.top, min(header.width, max(0.0, view_extent - offset)), header.height};

                if(get_enabled() && context.is_hovered(*this, visible_header))
                {
                    context.fill(header, render_style::HOVER_OVERLAY_COLOR);
                }

                auto text_rectangle = render_context::get_inset_rectangle(header, TAB_TEXT_PADDING, TAB_TEXT_PADDING);

                if(page_close_button_visible)
                {
                    double close_extent = min(TAB_CLOSE_BUTTON_EXTENT, vertical ? visible_header.height : visible_header.width);
                    render_rectangle_t close_rectangle = vertical ? render_rectangle_t{header.left, (visible_header.top + visible_header.height) - close_extent, header.width, close_extent} : render_rectangle_t{(visible_header.left + visible_header.width) - close_extent, header.top, close_extent, header.height};

                    if(get_enabled() && context.is_hovered(*this, close_rectangle))
                    {
                        context.fill(close_rectangle, render_style::HOVER_OVERLAY_COLOR);
                    }

                    double radius = max(0.0, (min(close_rectangle.width, close_rectangle.height) * 0.5) - TAB_CLOSE_ICON_PADDING);
                    double x = close_rectangle.left + (close_rectangle.width * 0.5);
                    double y = close_rectangle.top + (close_rectangle.height * 0.5);
                    uint32_t color = selected ? get_selected_tab_foreground_color() : get_tab_foreground_color();
                    context.draw_line(x - radius, y - radius, x + radius, y + radius, color);
                    context.draw_line(x - radius, y + radius, x + radius, y - radius, color);

                    if(vertical)
                    {
                        text_rectangle.height = max(0.0, close_rectangle.top - text_rectangle.top);
                    }
                    else
                    {
                        text_rectangle.width = max(0.0, close_rectangle.left - text_rectangle.left);
                    }
                }

                context.draw_text(page_list[index].get_text(), get_tab_font(), text_rectangle, selected ? get_selected_tab_foreground_color() : get_tab_foreground_color(), true);

                if((focus && selected) && (get_focus_target_index() == FOCUS_TARGET_HEADER))
                {
                    context.outline(header, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
                }

                offset += item_extent;
            }

            context.pop_clip();

            if(overflow)
            {
                double button_extent = get_scroll_button_extent(extent);

                for(size_t button = 0u;button < 2u;button++)
                {
                    double button_offset = view_extent + (static_cast<double>(button) * button_extent);
                    render_rectangle_t arrow = vertical ? render_rectangle_t{viewport.left, rectangle.top + button_offset, tab_extent, button_extent} : render_rectangle_t{rectangle.left + button_offset, viewport.top, button_extent, tab_extent};
                    context.fill(arrow, get_tab_background_color());

                    if(get_enabled() && context.is_hovered(*this, arrow))
                    {
                        context.fill(arrow, render_style::HOVER_OVERLAY_COLOR);
                    }

                    context.outline(arrow, render_style::NORMAL_OUTLINE_COLOR);
                    double center_x = arrow.left + (arrow.width * 0.5);
                    double center_y = arrow.top + (arrow.height * 0.5);
                    double arrow_size = min(arrow.width, arrow.height) * 0.2;
                    double direction = (button == 0u) ? -1.0 : 1.0;
                    double x1 = vertical ? (center_x - arrow_size) : (center_x - (direction * arrow_size));
                    double y1 = vertical ? (center_y - (direction * arrow_size)) : (center_y - arrow_size);
                    double x2 = vertical ? center_x : (center_x + (direction * arrow_size));
                    double y2 = vertical ? (center_y + (direction * arrow_size)) : center_y;
                    double x3 = vertical ? (center_x + arrow_size) : x1;
                    double y3 = vertical ? y1 : (center_y + arrow_size);
                    context.draw_line(x1, y1, x2, y2, get_tab_foreground_color());
                    context.draw_line(x2, y2, x3, y3, get_tab_foreground_color());

                    if(focus && (get_focus_target_index() == ((button == 0u) ? FOCUS_TARGET_PREVIOUS : FOCUS_TARGET_NEXT)))
                    {
                        context.outline(arrow, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
                    }
                }
            }
        }

        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
    }

    void tabcontrol::refresh_layout()
    {
        container_control::refresh_layout();
        tab_extent_cache.clear();
        tab_text_cache.clear();
        ensure_selected_visible();
    }

    void tabcontrol::notify_selected_index(int64_t previous)
    {
        auto retained_owner = get_retained_owner();
        int64_t next = selected_index;
        auto changed = notify_property_changed(U"selected_index", previous, next, &on_selected_index_changed);

        if(changed)
        {
            event_args_t event;
            on_selection_changed.call(*this, event);
        }
    }
}