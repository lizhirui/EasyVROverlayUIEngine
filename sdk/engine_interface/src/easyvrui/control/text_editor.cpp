#include "text_editor.h"
#include "easyvrui/common/require.h"
#include "scrollpanel.h"
#include "common/grapheme_map.h"
#include "common/text_encoding.h"
#include "common/error.h"
#include "core/ui_runtime.h"
#include "driver/text/text_engine.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <functional>
#include <limits>
#include <vector>

namespace easyvrui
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
        auto retained_owner = owner.get_retained_owner();
        invalidate_text_layout();

        if(!edit_active)
        {
            undo_list.clear();
            redo_list.clear();
        }

        set_selection(selection_anchor, selection_active);
    }

    void text_editor::invalidate_text_layout()
    {
        layout_dirty = true;
        caret_visibility_pending = true;
        boundary_dirty = true;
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
        auto retained_owner = owner.get_retained_owner();

        if(read_only == value)
        {
            return;
        }

        read_only = value;
        owner.invalidate();
    }

    bool text_editor::get_selectable() const
    {
        return selectable;
    }

    void text_editor::set_selectable(bool value)
    {
        auto retained_owner = owner.get_retained_owner();

        if(selectable == value)
        {
            return;
        }

        selectable = value;

        if(!value)
        {
            set_selection(0u, 0u);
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
        apply_selection(anchor, active, false);
    }

    void text_editor::apply_selection(uint64_t anchor, uint64_t active, bool at_wrapped_end)
    {
        const auto &text = get_text();
        auto retained_owner = owner.get_retained_owner();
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
        bool affinity_changed = caret_at_wrapped_end != at_wrapped_end;
        caret_at_wrapped_end = at_wrapped_end;
        selection_anchor = anchor;
        selection_active = active;
        vertical_navigation_active = false;

        if(changed || affinity_changed)
        {
            caret_visibility_pending = selectable;
            owner.invalidate();
        }

        if(changed)
        {
            event_args_t event;
            on_selection_changed.call(owner, event);
        }
    }

    void text_editor::set_selection_start(uint64_t value)
    {
        const auto &text = get_text();
        auto retained_owner = owner.get_retained_owner();
        uint64_t size = static_cast<uint64_t>(text.size());
        uint64_t start = min(value, size);
        uint64_t length = min(get_selection_length(), size - start);
        set_selection(start, start + length);
    }

    void text_editor::set_selection_length(uint64_t value)
    {
        const auto &text = get_text();
        auto retained_owner = owner.get_retained_owner();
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
        if(!read_only)
        {
            set_selected_text(value);
        }
    }

    void text_editor::set_selected_text(const u32string &value)
    {
        if(selectable)
        {
            replace_text(value);
        }
    }

    void text_editor::replace_text(const u32string &value)
    {
        auto retained_owner = owner.get_retained_owner();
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
        const auto &boundary = get_boundary_list();
        auto caret = lower_bound(boundary.begin(), boundary.end(), position);
        position = (caret == boundary.end()) ? boundary.back() : (*caret);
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

        auto retained_owner = owner.get_retained_owner();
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
        owner.invalidate();
        return true;
    }

    bool text_editor::get_can_undo() const
    {
        return ((!read_only && selectable) && !edit_active) && !undo_list.empty();
    }

    bool text_editor::get_can_redo() const
    {
        return ((!read_only && selectable) && !edit_active) && !redo_list.empty();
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
        auto retained_owner = owner.get_retained_owner();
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

    bool text_editor::get_wrap_enabled() const
    {
        return align_text && (multiline && !horizontal_scrollbar_visible);
    }

    void text_editor::update_layout() const
    {
        auto viewport = align_text ? get_text_viewport() : render_rectangle_t{};
        bool width_changed = viewport.width != layout_width;
        caret_visibility_pending = caret_visibility_pending || (align_text && (width_changed || (viewport.height != layout_height)));
        layout_width = viewport.width;
        layout_height = viewport.height;

        if((!layout_dirty && (layout_font == owner.get_font())) && !(get_wrap_enabled() && width_changed))
        {
            return;
        }

        auto measure = [this](const u32string &line)
        {
            return measure_text(line);
        };

        const auto &text = get_text();
        auto wrap_width = get_wrap_enabled() ? optional<double>{viewport.width} : nullopt;
        build_text_line_list(text, multiline, wrap_width, get_boundary_list(), measure, line_list);
        content_width = 0.0;

        for(const auto &line : line_list)
        {
            content_width = max(content_width, line.width);
        }

        layout_font = owner.get_font();
        layout_dirty = false;
        caret_visibility_pending = caret_visibility_pending || align_text;
    }

    double text_editor::get_line_height() const
    {
        if(multiline || align_text)
        {
            return max(1.0, static_cast<double>(owner.get_font().size) * render_style::TEXTBOX_LINE_HEIGHT_RATIO);
        }

        return max(1.0, get_text_viewport().height);
    }

    double text_editor::get_caret_offset(const text_line_t &line, size_t position) const
    {
        const auto &text = get_text();
        size_t relative = position - line.start;

        if(!align_text)
        {
            return measure_text(text.substr(line.start, relative));
        }

        const auto &font = owner.get_font();
        u32string_view row(text.data() + line.start, line.end - line.start);
        return owner.get_runtime().get_text_engine().get_caret_offset(row, font.family, font.size, font.bold, font.italic, static_cast<uint64_t>(relative));
    }

    double text_editor::get_line_left(size_t line, double viewport_width) const
    {
        if(align_text && (line_list[line].width <= viewport_width))
        {
            return get_text_alignment_offset(viewport_width - line_list[line].width, horizontal_alignment);
        }

        return -scroll_x;
    }

    double text_editor::get_block_top(double viewport_height) const
    {
        double height = static_cast<double>(line_list.size()) * get_line_height();
        return align_text ? get_text_alignment_offset(max(0.0, viewport_height - height), vertical_alignment) : 0.0;
    }

    rectangle_t text_editor::get_input_rectangle() const
    {
        ensure_caret_visible();
        auto viewport = get_text_viewport();
        double height = get_line_height();
        double block_top = get_block_top(viewport.height) - scroll_y;
        double first = max(0.0, floor(-block_top / height));
        double last = max(first, ceil((viewport.height - block_top) / height) - 1.0);
        double row = clamp(static_cast<double>(get_caret_line()), first, last);
        double row_top = block_top + (row * height);
        double top = floor(clamp(row_top, 0.0, viewport.height));
        double bottom = ceil(clamp(row_top + height, 0.0, viewport.height));
        return rectangle_t{static_cast<uint64_t>(viewport.left), static_cast<uint64_t>(viewport.top + top), static_cast<uint64_t>(viewport.width), static_cast<uint64_t>(bottom - top)};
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
        auto entry = upper_bound(line_list.begin(), line_list.end(), static_cast<size_t>(position), [](size_t value, const text_line_t &line)
        {
            return value < line.start;
        });

        return (entry == line_list.begin()) ? size_t{0u} : static_cast<size_t>((entry - line_list.begin()) - ptrdiff_t{1});
    }

    size_t text_editor::get_caret_line() const
    {
        size_t line = get_line_index(selection_active);

        if(caret_at_wrapped_end && ((line > 0u) && is_wrapped_line_end(line - size_t{1u}, selection_active)))
        {
            return line - size_t{1u};
        }

        return line;
    }

    bool text_editor::is_wrapped_line_end(size_t line, uint64_t position) const
    {
        size_t next = line + size_t{1u};
        return (next < line_list.size()) && ((line_list[line].end == position) && (line_list[next].start == position));
    }

    uint64_t text_editor::get_line_text_index(size_t line, double x) const
    {
        const auto &entry = line_list.at(line);
        const auto &text = get_text();
        auto begin = lower_bound(boundary_list.begin(), boundary_list.end(), static_cast<uint64_t>(entry.start));
        auto end = upper_bound(begin, boundary_list.end(), static_cast<uint64_t>(entry.end));

        if((begin == end) || ((entry.start == entry.end) || (!align_text && (x <= 0.0))))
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

        if(get_wrap_enabled() || (align_text && (content_width <= layout_width)))
        {
            return 0.0;
        }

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
        size_t index = get_caret_line();
        const auto &line = line_list[index];
        double x = get_caret_offset(line, caret);
        auto viewport = get_text_viewport();
        double available = max(0.0, viewport.width - render_style::TEXTBOX_SCROLL_PADDING);

        if(!get_wrap_enabled() && (!align_text || (line.width > viewport.width)))
        {
            if(x < scroll_x)
            {
                scroll_x = x;
            }
            else if(x > (scroll_x + available))
            {
                scroll_x = x - available;
            }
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
        return get_text_hit(local_x, local_y).first;
    }

    pair<uint64_t, bool> text_editor::get_text_hit(double local_x, double local_y) const
    {
        if(!isfinite(local_x) || !isfinite(local_y))
        {
            return {selection_active, caret_at_wrapped_end};
        }

        ensure_caret_visible();
        auto viewport = get_text_viewport();
        double y = max(0.0, ((local_y - viewport.top) + scroll_y) - get_block_top(viewport.height));
        size_t line = static_cast<size_t>(min(floor(y / get_line_height()), static_cast<double>(line_list.size() - size_t{1u})));
        uint64_t position = get_line_text_index(line, (local_x - viewport.left) - get_line_left(line, viewport.width));
        return {position, is_wrapped_line_end(line, position)};
    }

    void text_editor::move_vertical_selection(int32_t delta, bool extend)
    {
        auto retained_owner = owner.get_retained_owner();

        if(!multiline || (delta == 0))
        {
            return;
        }

        ensure_caret_visible();
        auto viewport = get_text_viewport();
        uint64_t active = min(selection_active, static_cast<uint64_t>(get_text().size()));
        size_t line = get_caret_line();

        if(!vertical_navigation_active)
        {
            preferred_caret_x = get_line_left(line, viewport.width) + get_caret_offset(line_list[line], static_cast<size_t>(active));
        }

        size_t target = static_cast<size_t>(clamp(static_cast<double>(line) + static_cast<double>(delta), 0.0, static_cast<double>(line_list.size() - size_t{1u})));
        uint64_t position = get_line_text_index(target, preferred_caret_x - get_line_left(target, viewport.width));
        apply_selection(extend ? selection_anchor : position, position, is_wrapped_line_end(target, position));
        vertical_navigation_active = true;
    }

    void text_editor::move_selection_line_boundary(bool end, bool extend)
    {
        auto retained_owner = owner.get_retained_owner();
        update_layout();
        size_t index = get_caret_line();
        const auto &line = line_list[index];
        uint64_t position = static_cast<uint64_t>(end ? line.end : line.start);
        apply_selection(extend ? selection_anchor : position, position, is_wrapped_line_end(index, position));
    }

    bool text_editor::get_multiline() const
    {
        return multiline;
    }

    void text_editor::set_multiline(bool value)
    {
        auto retained_owner = owner.get_retained_owner();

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
        auto retained_owner = owner.get_retained_owner();

        if(horizontal_scrollbar_visible != value)
        {
            horizontal_scrollbar_visible = value;
            layout_dirty = true;
            vertical_navigation_active = false;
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
        auto retained_owner = owner.get_retained_owner();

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
        size_t caret_line = get_caret_line();
        auto viewport = inside;

        if((align_text || horizontal_scrollbar_visible) || vertical_scrollbar_visible)
        {
            viewport = get_text_viewport();
            auto origin = context.get_rectangle(owner);
            viewport.left += origin.left;
            viewport.top += origin.top;
        }

        double row_height = get_line_height();
        double block_top = get_block_top(viewport.height);
        size_t first_line = min(line_list.size() - size_t{1u}, static_cast<size_t>(floor(scroll_y / row_height)));
        bool focused = (selectable && context.is_focused(owner)) && (owner.get_editor() != nullptr);
        context.push_clip(viewport);

        for(size_t index = first_line;index < line_list.size();index++)
        {
            const auto &line = line_list[index];
            double top = (viewport.top + block_top) + ((static_cast<double>(index) * row_height) - scroll_y);

            if(top >= (viewport.top + viewport.height))
            {
                break;
            }

            double offset = get_line_left(index, viewport.width);
            double left = viewport.left + offset;
            render_rectangle_t row{left, top, max(viewport.width - offset, line.width + render_style::TEXTBOX_TEXT_TRAILING_PADDING), row_height};
            auto row_text = text.substr(line.start, line.end - line.start);

            if(focused && (selection_start < selection_end))
            {
                size_t start = max(selection_start, line.start);
                size_t end = min(selection_end, line.end);
                bool selects_newline = ((line.end < text.size()) && (text[line.end] == U'\n')) && ((selection_start <= line.end) && (selection_end > line.end));
                double padding = (multiline || align_text) ? 0.0 : render_style::TEXTBOX_SELECTION_VERTICAL_PADDING;
                double newline_width = selects_newline ? (static_cast<double>(owner.get_font().size) * 0.5) : 0.0;

                auto fill_span = [&](double span_left, double span_width)
                {
                    auto selection = context.get_inset_rectangle(render_rectangle_t{left + span_left, top, span_width, row_height}, 0.0, 0.0, padding, padding);
                    context.fill(selection, render_style::TEXT_SELECTION_BACKGROUND_COLOR);
                };

                if((start < end) && align_text)
                {
                    const auto &font = owner.get_font();
                    auto span_list = owner.get_runtime().get_text_engine().get_selection_span_list(row_text, font.family, font.size, font.bold, font.italic, static_cast<uint64_t>(start - line.start), static_cast<uint64_t>(end - line.start));

                    if(selects_newline && !span_list.empty())
                    {
                        const auto &[span_left, span_width] = span_list.back();

                        if(abs((span_left + span_width) - get_caret_offset(line, line.end)) <= numeric_limits<float>::epsilon())
                        {
                            span_list.back().second += newline_width;
                            newline_width = 0.0;
                        }
                    }

                    for(const auto &[span_left, span_width] : span_list)
                    {
                        fill_span(span_left, span_width);
                    }
                }
                else if(start < end)
                {
                    double first = get_caret_offset(line, start);
                    double last = get_caret_offset(line, end);
                    fill_span(first, max(0.0, (last - first) + newline_width));
                    newline_width = 0.0;
                }

                if(newline_width > 0.0)
                {
                    fill_span(get_caret_offset(line, line.end), newline_width);
                }
            }

            context.draw_text(row_text, owner.get_font(), row, foreground);

            if(index != caret_line)
            {
                continue;
            }

            if(focused && context.is_blinking())
            {
                double caret_x = left + get_caret_offset(line, caret);
                double padding = (multiline || align_text) ? 0.0 : min(render_style::TEXTBOX_CARET_VERTICAL_PADDING, row_height * 0.5);

                if(align_text && (caret_x == (viewport.left + viewport.width)))
                {
                    caret_x -= render_style::TEXTBOX_CARET_THICKNESS * 0.5;
                }

                context.draw_line(caret_x, top + padding, caret_x, (top + row_height) - padding, foreground, render_style::TEXTBOX_CARET_THICKNESS);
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
}