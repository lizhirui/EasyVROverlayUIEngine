#include "text_editor.h"
#include "scrollpanel.h"
#include "common/grapheme_map.h"
#include "common/text_encoding.h"
#include "common/error.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <functional>
#include <vector>

namespace easyvr
{
    using namespace std;

    text_editor::text_editor(text_control &owner, function<const u32string &()> text_getter, function<void(const u32string &)> text_setter, double trailing_width) : owner(owner), text_getter(move(text_getter)), text_setter(move(text_setter)), trailing_width(trailing_width)
    {
    }

    text_editor::~text_editor() = default;

    text_control &text_editor::get_owner() const
    {
        return owner;
    }

    const u32string &text_editor::get_text() const
    {
        return text_getter();
    }

    void text_editor::set_text(const u32string &value)
    {
        text_setter(value);
    }

    u32string text_editor::normalize_text(const u32string &value) const
    {
        u32string normalized;
        normalized.reserve(value.size());

        for(size_t index = 0u;index < value.size();index++)
        {
            char32_t character = value[index];
            REQUIRE(is_valid_unicode_scalar(character), error_key_t::invalid_utf32_scalar);

            if(character == U'\r')
            {
                if(((index + size_t{1u}) < value.size()) && (value[index + size_t{1u}] == U'\n'))
                {
                    index++;
                }

                character = U'\n';
            }

            if((character != U'\n') || multiline)
            {
                normalized.push_back(character);
            }
        }

        if(max_length == 0u)
        {
            return normalized;
        }

        grapheme_map grapheme_index(normalized);
        const auto &normalized_boundary_list = grapheme_index.get_boundary_list();
        u32string result;
        uint64_t count = 0u;

        for(size_t index = 1u;index < normalized_boundary_list.size();index++)
        {
            size_t start = static_cast<size_t>(normalized_boundary_list[index - size_t{1u}]);
            size_t end = static_cast<size_t>(normalized_boundary_list[index]);
            uint64_t size = static_cast<uint64_t>(end - start);

            if(size > (max_length - count))
            {
                break;
            }

            result.append(normalized, start, end - start);
            count += size;
        }

        return result;
    }

    void text_editor::clamp_selection()
    {
        layout_dirty = true;
        caret_visibility_pending = true;

        if(edit_active)
        {
            return;
        }

        undo_list.clear();
        redo_list.clear();
        boundary_dirty = true;
        set_selection(selection_anchor, selection_active);
    }

    const vector<uint64_t> &text_editor::get_boundary_list() const
    {
        if(boundary_dirty)
        {
            grapheme_map grapheme_index(get_text());
            boundary_list = grapheme_index.get_boundary_list();
            boundary_dirty = false;
        }

        return boundary_list;
    }

    uint64_t text_editor::get_previous_boundary(uint64_t position) const
    {
        const auto &boundary = get_boundary_list();
        auto found = lower_bound(boundary.begin(), boundary.end(), position);
        return (found == boundary.begin()) ? boundary.front() : (*--found);
    }

    uint64_t text_editor::get_next_boundary(uint64_t position) const
    {
        const auto &boundary = get_boundary_list();
        auto found = upper_bound(boundary.begin(), boundary.end(), position);
        return (found == boundary.end()) ? boundary.back() : (*found);
    }

    void text_editor::update_edited_boundary_list(size_t start, const u32string &value)
    {
        auto found = lower_bound(boundary_list.begin(), boundary_list.end(), static_cast<uint64_t>(start));

        if(found != boundary_list.begin())
        {
            found--;
        }

        size_t restart = static_cast<size_t>(*found);
        grapheme_map grapheme_index(value.substr(restart));
        boundary_list.erase(found, boundary_list.end());

        for(uint64_t boundary : grapheme_index.get_boundary_list())
        {
            boundary_list.push_back(static_cast<uint64_t>(restart) + boundary);
        }
    }

    bool text_editor::get_read_only() const
    {
        return read_only;
    }

    void text_editor::set_read_only(bool value)
    {
        auto change = owner.get_change_guard();

        if(read_only == value)
        {
            return;
        }

        read_only = value;
        owner.invalidate();

        if(value)
        {
            set_composition(U"");
        }
    }

    bool text_editor::get_selectable() const
    {
        return selectable;
    }

    void text_editor::set_selectable(bool value)
    {
        auto change = owner.get_change_guard();

        if(selectable == value)
        {
            return;
        }

        selectable = value;

        if(!value)
        {
            set_selection(0u, 0u);
            set_composition(U"");
        }

        caret_visibility_pending = value;
        owner.invalidate();
    }

    uint64_t text_editor::get_selection_start() const
    {
        return min(selection_anchor, selection_active);
    }

    uint64_t text_editor::get_selection_length() const
    {
        return (selection_anchor > selection_active) ? (selection_anchor - selection_active) : (selection_active - selection_anchor);
    }

    uint64_t text_editor::get_selection_anchor() const
    {
        return selection_anchor;
    }

    uint64_t text_editor::get_selection_active() const
    {
        return selection_active;
    }

    void text_editor::set_selection(uint64_t anchor, uint64_t active)
    {
        const auto &text = get_text();
        auto change = owner.get_change_guard();
        const auto &boundary = get_boundary_list();
        uint64_t size = static_cast<uint64_t>(text.size());
        anchor = selectable ? min(anchor, size) : 0u;
        active = selectable ? min(active, size) : 0u;

        auto get_floor = [&boundary](uint64_t position)
        {
            auto found = upper_bound(boundary.begin(), boundary.end(), position);
            return (found == boundary.begin()) ? boundary.front() : (*--found);
        };

        auto get_ceiling = [&boundary](uint64_t position)
        {
            auto found = lower_bound(boundary.begin(), boundary.end(), position);
            return (found == boundary.end()) ? boundary.back() : (*found);
        };

        if(anchor < active)
        {
            anchor = get_floor(anchor);
            active = get_ceiling(active);
        }
        else if(anchor > active)
        {
            anchor = get_ceiling(anchor);
            active = get_floor(active);
        }
        else
        {
            anchor = get_floor(anchor);
            active = anchor;
        }

        bool changed = (selection_anchor != anchor) || (selection_active != active);
        selection_anchor = anchor;
        selection_active = active;
        vertical_navigation_active = false;

        if(changed)
        {
            caret_visibility_pending = selectable;
            owner.invalidate();
            event_data_t event{owner, {}, U"selection_changed"};
            event.data.insert(U"start", get_selection_start());
            event.data.insert(U"length", get_selection_length());
            on_selection_changed.call(owner, event);
        }
    }

    void text_editor::set_selection_start(uint64_t value)
    {
        const auto &text = get_text();
        auto change = owner.get_change_guard();
        uint64_t size = static_cast<uint64_t>(text.size());
        uint64_t start = min(value, size);
        uint64_t length = min(get_selection_length(), size - start);
        set_selection(start, start + length);
    }

    void text_editor::set_selection_length(uint64_t value)
    {
        const auto &text = get_text();
        auto change = owner.get_change_guard();
        uint64_t size = static_cast<uint64_t>(text.size());
        uint64_t start = get_selection_start();
        set_selection(start, start + min(value, size - start));
    }

    u32string text_editor::get_selected_text() const
    {
        const auto &text = get_text();
        return text.substr(static_cast<size_t>(get_selection_start()), static_cast<size_t>(get_selection_length()));
    }

    void text_editor::replace_selected_text(const u32string &value)
    {
        if(read_only || !selectable)
        {
            return;
        }

        auto change = owner.get_change_guard();
        const auto &text = get_text();
        size_t start = static_cast<size_t>(get_selection_start());
        size_t length = static_cast<size_t>(get_selection_length());
        u32string before = text.substr(0u, start);
        u32string after = text.substr(start + length);
        u32string inserted = normalize_text(value);

        if(!value.empty() && inserted.empty())
        {
            return;
        }

        if(max_length > 0u)
        {
            uint64_t retained = static_cast<uint64_t>(before.size() + after.size());
            uint64_t available = (retained >= max_length) ? uint64_t{0u} : (max_length - retained);
            grapheme_map grapheme_index(inserted);
            inserted.resize(static_cast<size_t>(grapheme_index.get_floor_boundary(min(available, static_cast<uint64_t>(inserted.size())))));

            if(!value.empty() && inserted.empty())
            {
                return;
            }
        }

        edit_record_t record{text.substr(start, length), inserted, static_cast<uint64_t>(start), selection_anchor, selection_active, 0u, 0u};
        u32string updated = (before + inserted) + after;
        bool changed = updated != text;
        get_boundary_list();
        edit_active = true;

        try
        {
            set_text(updated);
        }
        catch(...)
        {
            edit_active = false;
            boundary_dirty = true;
            throw;
        }

        edit_active = false;

        if((get_text() != updated) && (get_text() == ((before + record.removed) + after)))
        {
            boundary_dirty = true;
            set_selection(record.before_anchor, record.before_active);
            return;
        }

        if(get_text() == updated)
        {
            boundary_dirty = true;
            update_edited_boundary_list(start, get_text());
            boundary_dirty = false;
        }
        else
        {
            boundary_dirty = true;
        }

        uint64_t position = min(static_cast<uint64_t>(before.size() + inserted.size()), static_cast<uint64_t>(get_text().size()));
        set_selection(position, position);

        if(get_text() != updated)
        {
            undo_list.clear();
            redo_list.clear();
        }
        else if(changed)
        {
            record.after_anchor = selection_anchor;
            record.after_active = selection_active;
            undo_list.push_back(move(record));
            redo_list.clear();
        }
    }

    bool text_editor::restore_edit(bool forward)
    {
        auto &source = forward ? redo_list : undo_list;
        auto &destination = forward ? undo_list : redo_list;

        if(((read_only || !selectable) || edit_active) || source.empty())
        {
            return false;
        }

        auto change = owner.get_change_guard();
        auto record = source.back();
        const auto &expected = forward ? record.removed : record.inserted;
        const auto &replacement = forward ? record.inserted : record.removed;
        size_t position = static_cast<size_t>(record.position);
        const auto &text = get_text();

        if((position > text.size()) || ((expected.size() > (text.size() - position)) || (text.compare(position, expected.size(), expected) != 0)))
        {
            undo_list.clear();
            redo_list.clear();
            return false;
        }

        u32string updated = text;
        updated.replace(position, expected.size(), replacement);
        edit_active = true;

        try
        {
            set_text(updated);
        }
        catch(...)
        {
            edit_active = false;
            boundary_dirty = true;
            throw;
        }

        edit_active = false;
        boundary_dirty = true;
        layout_dirty = true;

        if(get_text() != updated)
        {
            undo_list.clear();
            redo_list.clear();
            return false;
        }

        source.pop_back();
        uint64_t anchor = forward ? record.after_anchor : record.before_anchor;
        uint64_t active = forward ? record.after_active : record.before_active;
        destination.push_back(move(record));
        set_selection(anchor, active);
        set_composition(U"");
        owner.invalidate();
        return true;
    }

    bool text_editor::undo()
    {
        return restore_edit(false);
    }

    bool text_editor::redo()
    {
        return restore_edit(true);
    }

    uint64_t text_editor::get_max_length() const
    {
        return max_length;
    }

    void text_editor::set_max_length(uint64_t value)
    {
        auto change = owner.get_change_guard();
        max_length = value;
        set_text(get_text());
        clamp_selection();
    }

    void text_editor::select(uint64_t start, uint64_t length)
    {
        const auto &text = get_text();
        uint64_t end = std::min(start, static_cast<uint64_t>(text.size()));
        set_selection(end, end + std::min(length, static_cast<uint64_t>(text.size()) - end));
    }

    void text_editor::replace_selection(const u32string &value)
    {
        if(!get_read_only())
        {
            replace_selected_text(value);
        }
    }

    const u32string &text_editor::get_composition() const
    {
        return composition;
    }

    void text_editor::set_composition(const u32string &value, const vector<u32string> &value_list, uint64_t index)
    {
        if((read_only || !selectable) && (!value.empty() || !value_list.empty()))
        {
            return;
        }

        auto change = owner.get_change_guard();
        uint64_t selected = value_list.empty() ? uint64_t{0u} : min(index, static_cast<uint64_t>(value_list.size() - size_t{1u}));

        if(((composition == value) && (candidate_list == value_list)) && (candidate_index == selected))
        {
            return;
        }

        composition = value;
        candidate_list = value_list;
        candidate_index = selected;
        owner.invalidate();
        event_data_t event{owner, {}, U"composition_changed"};
        event.data.insert(U"text", composition);
        event.data.insert(U"candidate_list", candidate_list);
        event.data.insert(U"candidate_index", candidate_index);
        on_composition_changed.call(owner, event);
    }

    double text_editor::get_trailing_width() const
    {
        return max(0.0, trailing_width);
    }

    double text_editor::measure_text(const u32string &value) const
    {
        if(measure_context)
        {
            return measure_context->measure(value, owner.get_font());
        }

        if(measure_handler)
        {
            return measure_handler(value, owner.get_font());
        }

        return static_cast<double>(value.size()) * static_cast<double>(owner.get_font().size);
    }

    void text_editor::update_layout() const
    {
        if(!layout_dirty && (layout_font == owner.get_font()))
        {
            return;
        }

        const auto &text = get_text();
        get_boundary_list();
        line_list.clear();
        content_width = 0.0;
        size_t start = 0u;

        for(size_t index = 0u;index <= text.size();index++)
        {
            if((index != text.size()) && (!multiline || (text[index] != U'\n')))
            {
                continue;
            }

            double width = measure_text(text.substr(start, index - start));
            line_list.push_back(line_layout_t{start, index, width});
            content_width = max(content_width, width);
            start = index + size_t{1u};
        }

        layout_font = owner.get_font();
        layout_dirty = false;
    }

    double text_editor::get_line_height() const
    {
        if(multiline)
        {
            return max(1.0, static_cast<double>(owner.get_font().size) * render_style::TEXTBOX_LINE_HEIGHT_RATIO);
        }

        return max(1.0, get_text_viewport().height);
    }

    render_rectangle_t text_editor::get_text_viewport() const
    {
        if(viewport_override)
        {
            return *viewport_override;
        }

        auto rectangle = scrollpanel::get_unclipped_rectangle(owner);
        double width = rectangle.width;
        double height = rectangle.height;
        double right = get_trailing_width() + render_style::TEXT_HORIZONTAL_PADDING;

        if(vertical_scrollbar_visible)
        {
            right += render_style::SCROLLBAR_WIDTH;
        }

        if(horizontal_scrollbar_visible)
        {
            height = max(0.0, height - render_style::SCROLLBAR_WIDTH);
        }

        return render_context::get_inset_rectangle(render_rectangle_t{0.0, 0.0, width, height}, render_style::TEXT_HORIZONTAL_PADDING, right);
    }

    void text_editor::set_viewport_override(optional<render_rectangle_t> value)
    {
        if(value.has_value() == viewport_override.has_value())
        {
            if(!value || (((value->left == viewport_override->left) && (value->top == viewport_override->top)) && ((value->width == viewport_override->width) && (value->height == viewport_override->height))))
            {
                return;
            }
        }

        viewport_override = value;
        caret_visibility_pending = true;
    }

    size_t text_editor::get_line_index(uint64_t position) const
    {
        auto entry = upper_bound(line_list.begin(), line_list.end(), static_cast<size_t>(position), [](size_t value, const line_layout_t &line)
        {
            return value < line.start;
        });

        return (entry == line_list.begin()) ? size_t{0u} : static_cast<size_t>((entry - line_list.begin()) - ptrdiff_t{1});
    }

    uint64_t text_editor::get_line_text_index(size_t line, double x) const
    {
        const auto &entry = line_list.at(line);
        const auto &text = get_text();
        auto begin = lower_bound(boundary_list.begin(), boundary_list.end(), static_cast<uint64_t>(entry.start));
        auto end = upper_bound(begin, boundary_list.end(), static_cast<uint64_t>(entry.end));

        if((begin == end) || (x <= 0.0))
        {
            return static_cast<uint64_t>(entry.start);
        }

        if(hit_test_handler)
        {
            u32string value = text.substr(entry.start, entry.end - entry.start);
            uint64_t relative = min(hit_test_handler(value, owner.get_font(), x), static_cast<uint64_t>(value.size()));
            uint64_t position = static_cast<uint64_t>(entry.start) + relative;
            auto boundary = lower_bound(begin, end, position);

            if((boundary == end) || ((*boundary) != position))
            {
                return (boundary == begin) ? (*begin) : (*(boundary - ptrdiff_t{1}));
            }

            return *boundary;
        }

        auto first = begin;
        auto last = end;

        while(first != last)
        {
            auto middle = first + ((last - first) / ptrdiff_t{2});
            double width = measure_text(text.substr(entry.start, static_cast<size_t>(*middle) - entry.start));

            if(width < x)
            {
                first = middle + ptrdiff_t{1};
            }
            else
            {
                last = middle;
            }
        }

        if(first == end)
        {
            return static_cast<uint64_t>(entry.end);
        }

        if(first == begin)
        {
            return *first;
        }

        uint64_t previous = *(first - ptrdiff_t{1});
        double left = measure_text(text.substr(entry.start, static_cast<size_t>(previous) - entry.start));
        double right = measure_text(text.substr(entry.start, static_cast<size_t>(*first) - entry.start));
        return ((x - left) < (right - x)) ? previous : (*first);
    }

    double text_editor::get_maximum_scroll_x() const
    {
        update_layout();
        return (content_width > 0.0) ? max(0.0, (content_width + render_style::TEXTBOX_SCROLL_PADDING) - get_text_viewport().width) : 0.0;
    }

    double text_editor::get_maximum_scroll_y() const
    {
        update_layout();
        return (multiline && !get_text().empty()) ? max(0.0, (static_cast<double>(line_list.size()) * get_line_height()) - get_text_viewport().height) : 0.0;
    }

    void text_editor::clamp_scroll() const
    {
        scroll_x = clamp(scroll_x, 0.0, get_maximum_scroll_x());
        scroll_y = clamp(scroll_y, 0.0, get_maximum_scroll_y());
    }

    double text_editor::get_scroll_x() const
    {
        clamp_scroll();
        return scroll_x;
    }

    double text_editor::get_scroll_y() const
    {
        clamp_scroll();
        return scroll_y;
    }

    void text_editor::scroll_by(double x, double y)
    {
        if(!isfinite(x) || !isfinite(y))
        {
            return;
        }

        double previous_x = scroll_x;
        double previous_y = scroll_y;
        scroll_x += x;
        scroll_y += y;
        clamp_scroll();
        caret_visibility_pending = false;

        if((scroll_x != previous_x) || (scroll_y != previous_y))
        {
            owner.invalidate();
        }
    }

    void text_editor::ensure_caret_visible() const
    {
        update_layout();
        clamp_scroll();

        if(!selectable || !caret_visibility_pending)
        {
            return;
        }

        const auto &text = get_text();
        size_t caret = min(text.size(), static_cast<size_t>(selection_active));
        size_t index = get_line_index(static_cast<uint64_t>(caret));
        const auto &line = line_list[index];
        double x = measure_text(text.substr(line.start, caret - line.start));
        auto viewport = get_text_viewport();
        double available = max(0.0, viewport.width - render_style::TEXTBOX_SCROLL_PADDING);

        if(x < scroll_x)
        {
            scroll_x = x;
        }
        else if(x > (scroll_x + available))
        {
            scroll_x = x - available;
        }

        double top = static_cast<double>(index) * get_line_height();
        double bottom = top + get_line_height();

        if(top < scroll_y)
        {
            scroll_y = top;
        }
        else if(bottom > (scroll_y + viewport.height))
        {
            scroll_y = bottom - viewport.height;
        }

        clamp_scroll();
        caret_visibility_pending = false;
    }

    uint64_t text_editor::get_text_index(double local_x, double local_y) const
    {
        if(!isfinite(local_x) || !isfinite(local_y))
        {
            return selection_active;
        }

        update_layout();
        ensure_caret_visible();
        auto viewport = get_text_viewport();
        double y = max(0.0, (local_y - viewport.top) + scroll_y);
        double index = min(floor(y / get_line_height()), static_cast<double>(line_list.size() - size_t{1u}));
        return get_line_text_index(static_cast<size_t>(index), (local_x - viewport.left) + scroll_x);
    }

    void text_editor::move_vertical_selection(int32_t delta, bool extend)
    {
        if(!multiline || (delta == 0))
        {
            return;
        }

        update_layout();
        uint64_t active = min(selection_active, static_cast<uint64_t>(get_text().size()));
        size_t line = get_line_index(active);

        if(!vertical_navigation_active)
        {
            preferred_caret_x = measure_text(get_text().substr(line_list[line].start, static_cast<size_t>(active) - line_list[line].start));
        }

        double target = clamp(static_cast<double>(line) + static_cast<double>(delta), 0.0, static_cast<double>(line_list.size() - size_t{1u}));
        uint64_t position = get_line_text_index(static_cast<size_t>(target), preferred_caret_x);
        set_selection(extend ? selection_anchor : position, position);
        vertical_navigation_active = true;
    }

    void text_editor::move_selection_line_boundary(bool end, bool extend)
    {
        update_layout();
        const auto &line = line_list[get_line_index(selection_active)];
        uint64_t position = static_cast<uint64_t>(end ? line.end : line.start);
        set_selection(extend ? selection_anchor : position, position);
    }

    bool text_editor::get_multiline() const
    {
        return multiline;
    }

    void text_editor::set_multiline(bool value)
    {
        auto change = owner.get_change_guard();

        if(multiline == value)
        {
            return;
        }

        multiline = value;
        layout_dirty = true;
        caret_visibility_pending = true;
        set_text(get_text());
        clamp_selection();
        owner.invalidate();
    }

    bool text_editor::get_horizontal_scrollbar_visible() const
    {
        return horizontal_scrollbar_visible;
    }

    void text_editor::set_horizontal_scrollbar_visible(bool value)
    {
        auto change = owner.get_change_guard();

        if(horizontal_scrollbar_visible != value)
        {
            horizontal_scrollbar_visible = value;
            caret_visibility_pending = true;
            scrollbar_drag_active = false;
            owner.invalidate();
        }
    }

    bool text_editor::get_vertical_scrollbar_visible() const
    {
        return vertical_scrollbar_visible;
    }

    void text_editor::set_vertical_scrollbar_visible(bool value)
    {
        auto change = owner.get_change_guard();

        if(vertical_scrollbar_visible != value)
        {
            vertical_scrollbar_visible = value;
            caret_visibility_pending = true;
            scrollbar_drag_active = false;
            owner.invalidate();
        }
    }

    void text_editor::set_measure_handler(function<double(const u32string &, const font_t &)> handler)
    {
        measure_handler = move(handler);
        layout_dirty = true;
        caret_visibility_pending = true;
    }

    void text_editor::set_hit_test_handler(function<uint64_t(const u32string &, const font_t &, double)> handler)
    {
        hit_test_handler = move(handler);
    }

    bool text_editor::contains_point(const render_rectangle_t &rectangle, double x, double y)
    {
        return ((x >= rectangle.left) && (x < (rectangle.left + rectangle.width))) && ((y >= rectangle.top) && (y < (rectangle.top + rectangle.height)));
    }

    text_editor::scrollbar_geometry_t text_editor::get_scrollbar_geometry(bool vertical) const
    {
        auto rectangle = scrollpanel::get_unclipped_rectangle(owner);
        double width = rectangle.width;
        double height = rectangle.height;
        double bar_width = min(render_style::SCROLLBAR_WIDTH, width);
        double bar_height = min(render_style::SCROLLBAR_WIDTH, height);
        render_rectangle_t track = vertical ? render_rectangle_t{width - bar_width, 0.0, bar_width, max(0.0, height - (horizontal_scrollbar_visible ? bar_height : 0.0))} : render_rectangle_t{0.0, height - bar_height, max(0.0, width - (vertical_scrollbar_visible ? bar_width : 0.0)), bar_height};
        double extent = vertical ? track.height : track.width;
        double viewport = vertical ? get_text_viewport().height : get_text_viewport().width;
        double maximum = vertical ? get_maximum_scroll_y() : get_maximum_scroll_x();
        double content = viewport + maximum;
        double thumb_extent = (content > 0.0) ? min(extent, max(render_style::SCROLLBAR_MINIMUM_THUMB_SIZE, extent * (viewport / content))) : extent;
        double offset = vertical ? scroll_y : scroll_x;
        double position = (maximum > 0.0) ? ((extent - thumb_extent) * (offset / maximum)) : 0.0;
        render_rectangle_t thumb = vertical ? render_rectangle_t{track.left, position, track.width, thumb_extent} : render_rectangle_t{position, track.top, thumb_extent, track.height};
        return scrollbar_geometry_t{track, thumb, maximum};
    }

    bool text_editor::is_scrollbar_at(double local_x, double local_y) const
    {
        update_layout();
        clamp_scroll();
        return (vertical_scrollbar_visible && contains_point(get_scrollbar_geometry(true).track, local_x, local_y)) || (horizontal_scrollbar_visible && contains_point(get_scrollbar_geometry(false).track, local_x, local_y));
    }

    bool text_editor::begin_scrollbar_drag(double local_x, double local_y)
    {
        end_scrollbar_drag();
        update_layout();
        clamp_scroll();

        for(bool vertical : {true, false})
        {
            if(vertical ? !vertical_scrollbar_visible : !horizontal_scrollbar_visible)
            {
                continue;
            }

            auto geometry = get_scrollbar_geometry(vertical);

            if(!contains_point(geometry.track, local_x, local_y))
            {
                continue;
            }

            scrollbar_drag_vertical = vertical;
            scrollbar_drag_active = geometry.maximum > 0.0;
            double coordinate = vertical ? local_y : local_x;
            double start = vertical ? geometry.thumb.top : geometry.thumb.left;
            double extent = vertical ? geometry.thumb.height : geometry.thumb.width;
            scrollbar_drag_offset = contains_point(geometry.thumb, local_x, local_y) ? (coordinate - start) : (extent * 0.5);

            if(scrollbar_drag_active)
            {
                update_scrollbar_drag(local_x, local_y);
            }

            return true;
        }

        return false;
    }

    void text_editor::update_scrollbar_drag(double local_x, double local_y)
    {
        if((!scrollbar_drag_active || !isfinite(local_x)) || !isfinite(local_y))
        {
            return;
        }

        auto geometry = get_scrollbar_geometry(scrollbar_drag_vertical);
        double start = scrollbar_drag_vertical ? geometry.track.top : geometry.track.left;
        double extent = scrollbar_drag_vertical ? geometry.track.height : geometry.track.width;
        double thumb = scrollbar_drag_vertical ? geometry.thumb.height : geometry.thumb.width;
        double coordinate = scrollbar_drag_vertical ? local_y : local_x;
        double position = clamp((coordinate - start) - scrollbar_drag_offset, 0.0, max(0.0, extent - thumb));
        double offset = (extent > thumb) ? ((position / (extent - thumb)) * geometry.maximum) : 0.0;
        scroll_by(scrollbar_drag_vertical ? 0.0 : (offset - scroll_x), scrollbar_drag_vertical ? (offset - scroll_y) : 0.0);
    }

    void text_editor::end_scrollbar_drag()
    {
        scrollbar_drag_active = false;
    }

    void text_editor::render_scrollbar(render_context &context, const render_rectangle_t &origin, bool vertical) const
    {
        auto geometry = get_scrollbar_geometry(vertical);
        geometry.track.left += origin.left;
        geometry.track.top += origin.top;
        geometry.thumb.left += origin.left;
        geometry.thumb.top += origin.top;
        context.fill(geometry.track, render_style::SCROLLBAR_TRACK_COLOR);
        uint32_t color = owner.get_enabled() ? render_style::SCROLLBAR_THUMB_COLOR : render_style::get_disabled_color(render_style::SCROLLBAR_THUMB_COLOR);
        context.fill(geometry.thumb, color);

        if(owner.get_enabled() && context.is_hovered(owner, geometry.thumb))
        {
            context.fill(geometry.thumb, render_style::HOVER_OVERLAY_COLOR);
        }
    }

    void text_editor::render_text(render_context &context, const render_rectangle_t &inside, uint32_t foreground) const
    {
        struct measure_scope_t
        {
            const text_editor &editor;
            render_context *previous;

            ~measure_scope_t()
            {
                editor.measure_context = previous;
            }
        };

        measure_scope_t scope{*this, measure_context};
        measure_context = &context;

        if(!measure_handler)
        {
            layout_dirty = true;
        }

        update_layout();
        ensure_caret_visible();
        const auto &text = get_text();
        size_t selection_start = min(text.size(), static_cast<size_t>(get_selection_start()));
        size_t selection_end = min(text.size(), selection_start + static_cast<size_t>(get_selection_length()));
        size_t caret = min(text.size(), static_cast<size_t>(get_selection_active()));
        size_t caret_line = get_line_index(static_cast<uint64_t>(caret));
        auto viewport = inside;

        if(horizontal_scrollbar_visible || vertical_scrollbar_visible)
        {
            viewport = get_text_viewport();
            auto origin = context.get_rectangle(owner);
            viewport.left += origin.left;
            viewport.top += origin.top;
        }

        double row_height = get_line_height();
        size_t first_line = min(line_list.size() - size_t{1u}, static_cast<size_t>(floor(scroll_y / row_height)));
        bool focused = (selectable && context.is_focused(owner)) && (owner.get_editor() != nullptr);
        context.push_clip(viewport);

        for(size_t index = first_line;index < line_list.size();index++)
        {
            const auto &line = line_list[index];
            double top = viewport.top + ((static_cast<double>(index) * row_height) - scroll_y);

            if(top >= (viewport.top + viewport.height))
            {
                break;
            }

            double left = viewport.left - scroll_x;
            render_rectangle_t row{left, top, max(viewport.width + scroll_x, line.width + render_style::TEXTBOX_TEXT_TRAILING_PADDING), row_height};

            if(focused && (selection_start < selection_end))
            {
                size_t start = max(selection_start, line.start);
                size_t end = min(selection_end, line.end);

                if((start < end) || ((selection_start <= line.end) && (selection_end > line.end)))
                {
                    double first = context.measure(text.substr(line.start, start - line.start), owner.get_font());
                    double last = context.measure(text.substr(line.start, end - line.start), owner.get_font());

                    if(selection_end > line.end)
                    {
                        last += static_cast<double>(owner.get_font().size) * 0.5;
                    }

                    double padding = multiline ? 0.0 : render_style::TEXTBOX_SELECTION_VERTICAL_PADDING;
                    auto selection = context.get_inset_rectangle(render_rectangle_t{left + first, top, max(0.0, last - first), row_height}, 0.0, 0.0, padding, padding);
                    context.fill(selection, render_style::TEXT_SELECTION_BACKGROUND_COLOR);
                }
            }

            context.draw_text(text.substr(line.start, line.end - line.start), owner.get_font(), row, foreground);

            if(index != caret_line)
            {
                continue;
            }

            double caret_x = left + context.measure(text.substr(line.start, caret - line.start), owner.get_font());

            if(focused && context.is_blinking())
            {
                double padding = multiline ? 0.0 : min(render_style::TEXTBOX_CARET_VERTICAL_PADDING, row_height * 0.5);
                context.draw_line(caret_x, top + padding, caret_x, (top + row_height) - padding, foreground, render_style::TEXTBOX_CARET_THICKNESS);
            }

            if(focused && !composition.empty())
            {
                double width = context.measure(composition, owner.get_font());
                render_rectangle_t composition_rectangle{caret_x, top, width, row_height};
                context.fill(composition_rectangle, owner.get_background_color());
                context.draw_text(composition, owner.get_font(), composition_rectangle, foreground);
                double underline_y = (top + row_height) - COMPOSITION_UNDERLINE_OFFSET;
                context.draw_line(caret_x, underline_y, caret_x + width, underline_y, foreground, COMPOSITION_UNDERLINE_THICKNESS);
            }
        }

        context.pop_clip();
        auto rectangle = context.get_rectangle(owner);

        if(vertical_scrollbar_visible)
        {
            render_scrollbar(context, rectangle, true);
        }

        if(horizontal_scrollbar_visible)
        {
            render_scrollbar(context, rectangle, false);
        }
    }

    const vector<u32string> &text_editor::get_candidate_list() const
    {
        return candidate_list;
    }

    uint64_t text_editor::get_candidate_index() const
    {
        return candidate_index;
    }

    void text_editor::set_candidate_index(uint64_t value)
    {
        set_composition(composition, candidate_list, value);
    }

    void text_editor::render_candidate_list(render_context &context) const
    {
        if(((candidate_list.empty() || !context.is_focused(owner)) || get_read_only()) || !selectable)
        {
            return;
        }

        auto rectangle = context.get_rectangle(owner);
        const control *owner_control = &owner;
        const control *root = owner_control;

        while(auto parent = dynamic_cast<const control *>(root->get_parent()))
        {
            root = parent;
        }

        auto viewport = context.get_rectangle(*root);
        double top_limit = viewport.top + root->get_content_top();
        double row_height = max(CANDIDATE_MINIMUM_ROW_HEIGHT, static_cast<double>(owner.get_font().size) + CANDIDATE_FONT_PADDING);
        double available = max(0.0, (viewport.top + viewport.height) - top_limit);
        size_t visible = min(CANDIDATE_VISIBLE_ROW_COUNT, candidate_list.size());

        if(available < (static_cast<double>(visible) * row_height))
        {
            visible = static_cast<size_t>(available / row_height);
        }

        if(visible == 0u)
        {
            return;
        }

        size_t offset = (static_cast<size_t>(candidate_index) / visible) * visible;
        double width = max(CANDIDATE_MINIMUM_WIDTH, rectangle.width);

        for(size_t index = offset;(index < candidate_list.size()) && ((index - offset) < visible);index++)
        {
            width = max(width, context.measure(candidate_list[index], owner.get_font()) + (render_style::TEXT_HORIZONTAL_PADDING * 2.0));
        }

        double height = static_cast<double>(visible) * row_height;
        double left = clamp(rectangle.left, viewport.left, max(viewport.left, (viewport.left + viewport.width) - width));
        double top = clamp(rectangle.top + rectangle.height, top_limit, max(top_limit, (viewport.top + viewport.height) - height));
        render_rectangle_t popup{left, top, min(width, (viewport.left + viewport.width) - left), height};
        context.push_clip(popup);
        context.fill(popup, owner.get_background_color());

        for(size_t index = offset;(index < candidate_list.size()) && ((index - offset) < visible);index++)
        {
            double row_top = popup.top + (static_cast<double>(index - offset) * row_height);
            render_rectangle_t row{popup.left, row_top, popup.width, row_height};
            bool selected = static_cast<uint64_t>(index) == candidate_index;

            if(selected)
            {
                context.fill(row, render_style::SELECTED_ITEM_BACKGROUND_COLOR);
            }

            auto text_rectangle = context.get_inset_rectangle(row, render_style::TEXT_HORIZONTAL_PADDING, render_style::TEXT_HORIZONTAL_PADDING);
            context.draw_text(candidate_list[index], owner.get_font(), text_rectangle, selected ? render_style::SELECTED_TEXT_FOREGROUND_COLOR : owner.get_foreground_color());
        }

        context.pop_clip();
        context.outline(popup, render_style::ITEM_LIST_OUTLINE_COLOR);
    }
}