#include "menubar.h"
#include "easyvrui/common/require.h"
#include "menuitem.h"
#include "window.h"
#include "core/ui_runtime.h"
#include "common/keyboard_key.h"
#include "drawing_image.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <string_view>
#include <utility>

namespace easyvrui
{
    using namespace std;

    menubar::menubar(const u32string &name) : menu_container(name, U"menubar")
    {
    }

    bool menubar::is_focusable() const
    {
        return true;
    }

    const font_t &menubar::get_font() const
    {
        return font;
    }

    void menubar::set_font(const font_t &value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = font;
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::font_size_invalid);
        font = value;
        refresh_layout();
        notify_property_changed(U"font", previous, font, &on_font_changed);
    }

    uint64_t menubar::get_row_height() const
    {
        return row_height;
    }

    void menubar::set_row_height(uint64_t value)
    {
        auto retained_owner = get_retained_owner();
        auto previous = row_height;
        REQUIRE(value > 0u, error_key_t::positive_row_height_required);

        if(auto surface = dynamic_cast<window *>(get_parent()); surface && get_visible())
        {
            surface->validate_menu_height(value);
        }

        row_height = value;
        refresh_layout();
        notify_property_changed(U"row_height", previous, row_height, &on_row_height_changed);
    }

    bool menubar::get_is_open() const
    {
        return menu_mode;
    }

    bool menubar::get_is_submenu_open(const menuitem &item) const
    {
        return ranges::find(open_path, item.get_id()) != open_path.end();
    }

    shared_ptr<menuitem> menubar::get_item_by_id(uint64_t id) const
    {
        auto item = dynamic_pointer_cast<menuitem>(get_runtime().get_widget(id));
        return (item && (item->get_menubar() == this)) ? item : nullptr;
    }

    vector<shared_ptr<menuitem>> menubar::get_visible_item_list(const menu_container &owner, bool selectable) const
    {
        vector<shared_ptr<menuitem>> result;
        shared_ptr<menuitem> separator;

        for(auto child : owner.get_control_list().get_item_list())
        {
            auto item = dynamic_pointer_cast<menuitem>(get_runtime().get_widget(child->get_id()));

            if((!item || item->get_disposed()) || (!item->get_visible() || (selectable && !item->get_enabled())))
            {
                continue;
            }

            if(item->get_separator())
            {
                if((!selectable && !result.empty()) && !separator)
                {
                    separator = move(item);
                }

                continue;
            }

            if(separator)
            {
                result.push_back(move(separator));
            }

            result.push_back(move(item));
        }

        return result;
    }

    bool menubar::get_is_available(const menuitem &item) const
    {
        if((!get_visible() || !get_enabled()) || get_disposed())
        {
            return false;
        }

        const control *current = &item;

        while(current != this)
        {
            if((!current || current->get_disposed()) || (!current->get_visible() || !current->get_enabled()))
            {
                return false;
            }

            auto menu_parent = dynamic_cast<const menu_container *>(current->get_parent());

            if(!menu_parent || !menu_parent->get_control_list().contains(*current))
            {
                return false;
            }

            current = menu_parent;
        }

        auto surface = get_runtime().get_owning_window(*this);
        return (surface && (surface->get_menu().get() == this)) && (get_runtime().is_interactable(*surface) && !item.get_separator());
    }

    u32string menubar::get_label(const u32string &text) const
    {
        u32string result;

        for(size_t index = 0u;index < text.size();index++)
        {
            if(text[index] == U'&')
            {
                if(((index + 1u) < text.size()) && (text[index + 1u] == U'&'))
                {
                    result += U'&';
                    index++;
                }

                continue;
            }

            result += text[index];
        }

        return result;
    }

    u32string menubar::get_normalized_key(const u32string &key) const
    {
        u32string result;

        for(auto value : key)
        {
            if(value != U' ')
            {
                result += ((value >= U'A') && (value <= U'Z')) ? static_cast<char32_t>(value + (U'a' - U'A')) : value;
            }
        }

        if((result.size() == 4u) && result.starts_with(U"key"))
        {
            result.erase(0u, 3u);
        }

        static constexpr u32string_view ARROW_PREFIX = U"arrow";

        if(result.starts_with(ARROW_PREFIX))
        {
            auto suffix = result.substr(ARROW_PREFIX.size());

            if(((suffix == U"left") || (suffix == U"right")) || ((suffix == U"up") || (suffix == U"down")))
            {
                return suffix;
            }
        }

        return result;
    }

    char32_t menubar::get_mnemonic(const u32string &text) const
    {
        auto index = get_mnemonic_index(text);

        if(index == u32string::npos)
        {
            return U'\0';
        }

        auto key = get_normalized_key(text.substr(index, 1u));
        return key.empty() ? U'\0' : key.front();
    }

    size_t menubar::get_mnemonic_index(const u32string &text) const
    {
        for(size_t index = 0u;(index + 1u) < text.size();index++)
        {
            if(text[index] == U'&')
            {
                if(text[index + 1u] == U'&')
                {
                    index++;
                    continue;
                }

                return index + 1u;
            }
        }

        return u32string::npos;
    }

    bool menubar::get_shortcut_matches(const u32string &shortcut, const u32string &key, bool shift, bool ctrl, bool alt, bool meta) const
    {
        auto value = get_normalized_key(shortcut);

        if(value.empty())
        {
            return false;
        }

        bool wanted_shift = false;
        bool wanted_ctrl = false;
        bool wanted_alt = false;
        bool wanted_meta = false;
        size_t start = 0u;
        auto separator = value.find(U'+');

        while(separator != u32string::npos)
        {
            auto token = value.substr(start, separator - start);

            if((token == U"ctrl") || (token == U"control"))
            {
                wanted_ctrl = true;
            }
            else if(token == U"shift")
            {
                wanted_shift = true;
            }
            else if(token == U"alt")
            {
                wanted_alt = true;
            }
            else if(((token == U"meta") || (token == U"win")) || (token == U"super"))
            {
                wanted_meta = true;
            }
            else
            {
                return false;
            }

            start = separator + 1u;
            separator = value.find(U'+', start);
        }

        return (((wanted_shift == shift) && (wanted_ctrl == ctrl)) && ((wanted_alt == alt) && (wanted_meta == meta))) && (get_normalized_key(value.substr(start)) == get_normalized_key(key));
    }

    double menubar::get_text_width(const u32string &text) const
    {
        double value = get_runtime().measure ? get_runtime().measure(text, font) : (static_cast<double>(text.size()) * static_cast<double>(font.size));
        return isfinite(value) ? ceil(max(0.0, value)) : 0.0;
    }

    shared_ptr<const menubar::layout_t> menubar::get_layout() const
    {
        auto surface = get_runtime().get_owning_window(*this);

        if((!surface || !get_visible()) || get_disposed())
        {
            return make_shared<layout_t>();
        }

        auto body = surface->get_body_rectangle();
        auto header = surface->get_menu_rectangle();
        array<double, 8u> rectangle{body.left, body.top, body.width, body.height, header.left, header.top, header.width, header.height};
        uint64_t current_revision = get_runtime().get_revision(*this);

        if((!layout_cache || (layout_revision != current_revision)) || (layout_rectangle != rectangle))
        {
            layout_cache = make_shared<layout_t>(calculate_layout(body, header));
            layout_revision = current_revision;
            layout_rectangle = rectangle;
        }

        return layout_cache;
    }

    menubar::layout_t menubar::calculate_layout(const render_rectangle_t &body, const render_rectangle_t &rectangle) const
    {
        layout_t result;
        double right = rectangle.left + rectangle.width;
        double left = min(right, rectangle.left + TEXT_PADDING);
        auto header_list = get_visible_item_list(*this, false);
        auto first = first_visible_map.find(get_id());
        size_t offset = ((first == first_visible_map.end()) || header_list.empty()) ? 0u : min(first->second, header_list.size() - size_t{1u});

        for(size_t index = offset;index < header_list.size();index++)
        {
            const auto &item = header_list[index];

            if(item->get_separator() && (index == offset))
            {
                continue;
            }

            double wanted = item->get_separator() ? SEPARATOR_HEIGHT : (get_text_width(get_label(item->get_text())) + (TEXT_PADDING * 2.0));
            wanted += item->get_icon() ? ICON_EXTENT : 0.0;
            double width = min(wanted, max(0.0, right - left));

            if((width <= 0.0) || (item->get_separator() && (width >= (right - left))))
            {
                break;
            }

            result.row_list.push_back({item, {left, rectangle.top, width, rectangle.height}, true});
            left += width;
        }

        for(auto parent_id : open_path)
        {
            auto menu_parent = get_item_by_id(parent_id);

            if((!menu_parent || !menu_parent->get_visible()) || !menu_parent->get_enabled())
            {
                break;
            }

            auto anchor = ranges::find_if(result.row_list, [parent_id](const row_t &row)
            {
                return row.item->get_id() == parent_id;
            });

            if(anchor == result.row_list.end())
            {
                break;
            }

            auto anchor_rectangle = anchor->rectangle;
            bool header = anchor->header;
            auto child_list = get_visible_item_list(*menu_parent, false);
            double width = MINIMUM_POPUP_WIDTH;
            double wanted_height = 0.0;

            for(const auto &item : child_list)
            {
                wanted_height += item->get_separator() ? SEPARATOR_HEIGHT : static_cast<double>(row_height);
                double extent = (get_text_width(get_label(item->get_text())) + get_text_width(item->get_shortcut())) + ((ICON_EXTENT * 2.0) + (TEXT_PADDING * 3.0));
                width = max(width, extent);
            }

            width = min(width, body.width);
            double height = min(wanted_height, body.height);
            double popup_left = header ? anchor_rectangle.left : (anchor_rectangle.left + anchor_rectangle.width);
            double popup_top = header ? (anchor_rectangle.top + anchor_rectangle.height) : anchor_rectangle.top;
            double body_right = body.left + body.width;
            double body_bottom = body.top + body.height;

            if(!header && ((popup_left + width) > body_right))
            {
                popup_left = anchor_rectangle.left - width;
            }

            if(header)
            {
                double below = max(0.0, body_bottom - popup_top);
                double above = max(0.0, anchor_rectangle.top - body.top);

                if((wanted_height > below) && (above > below))
                {
                    height = min(wanted_height, above);
                    popup_top = anchor_rectangle.top - height;
                }
                else
                {
                    height = min(wanted_height, below);
                }
            }

            popup_left = clamp(popup_left, body.left, body_right - width);
            popup_top = clamp(popup_top, body.top, body_bottom - height);
            render_rectangle_t popup{popup_left, popup_top, width, height};
            result.popup_list.push_back({menu_parent, popup});
            first = first_visible_map.find(parent_id);
            offset = ((first == first_visible_map.end()) || child_list.empty()) ? 0u : min(first->second, child_list.size() - size_t{1u});
            double top = popup_top;

            for(size_t index = offset;index < child_list.size();index++)
            {
                const auto &item = child_list[index];

                if(item->get_separator() && (top == popup_top))
                {
                    continue;
                }

                double extent = item->get_separator() ? SEPARATOR_HEIGHT : static_cast<double>(row_height);
                double visible_height = min(extent, max(0.0, (popup_top + height) - top));

                if((visible_height <= 0.0) || (item->get_separator() && (visible_height >= ((popup_top + height) - top))))
                {
                    break;
                }

                result.row_list.push_back({item, {popup_left, top, width, visible_height}, false});
                top += extent;
            }
        }

        return result;
    }

    render_rectangle_t menubar::get_item_rectangle(const menuitem &item) const
    {
        auto layout = get_layout();

        for(const auto &row : layout->row_list)
        {
            if(row.item.get() == &item)
            {
                return row.rectangle;
            }
        }

        return {};
    }

    render_rectangle_t menubar::get_popup_rectangle(const menuitem &item) const
    {
        auto layout = get_layout();

        for(const auto &popup : layout->popup_list)
        {
            if(popup.item.get() == &item)
            {
                return popup.rectangle;
            }
        }

        return {};
    }

    menuitem *menubar::get_item_at(double left, double top) const
    {
        if(!isfinite(left) || !isfinite(top))
        {
            return nullptr;
        }

        auto layout = get_layout();

        for(auto iterator = layout->row_list.rbegin();iterator != layout->row_list.rend();iterator++)
        {
            const auto &rectangle = iterator->rectangle;

            if(((left >= rectangle.left) && (left < (rectangle.left + rectangle.width))) && ((top >= rectangle.top) && (top < (rectangle.top + rectangle.height))))
            {
                return iterator->item.get();
            }
        }

        return nullptr;
    }

    bool menubar::contains_point(double left, double top) const
    {
        auto surface = get_runtime().get_owning_window(*this);

        if(((!surface || !get_visible()) || !isfinite(left)) || !isfinite(top))
        {
            return false;
        }

        auto contains = [left, top](const render_rectangle_t &rectangle)
        {
            return ((left >= rectangle.left) && (left < (rectangle.left + rectangle.width))) && ((top >= rectangle.top) && (top < (rectangle.top + rectangle.height)));
        };

        if(contains(surface->get_menu_rectangle()))
        {
            return true;
        }

        auto layout = get_layout();

        for(const auto &popup : layout->popup_list)
        {
            if(contains(popup.rectangle))
            {
                return true;
            }
        }

        return false;
    }

    bool menubar::begin_menu()
    {
        auto surface = get_runtime().get_owning_window(*this);

        if((!surface || !get_visible()) || (!get_enabled() || !get_runtime().is_interactable(*surface)))
        {
            return false;
        }

        if(menu_mode)
        {
            return true;
        }

        previous_focus = get_runtime().focus;
        menu_mode = true;
        revision++;
        uint64_t expected = revision;
        get_runtime().set_focus(get_id());

        try
        {
            get_runtime().emit_event(*this, control_input_type_t::none, on_opening);
        }
        catch(...)
        {
            close();
            throw;
        }

        return (menu_mode && (revision == expected)) && (surface->get_menu().get() == this);
    }

    const menu_container *menubar::get_scroll_container(double left, double top) const
    {
        auto contains = [left, top](const render_rectangle_t &rectangle)
        {
            return ((left >= rectangle.left) && (left < (rectangle.left + rectangle.width))) && ((top >= rectangle.top) && (top < (rectangle.top + rectangle.height)));
        };

        auto layout = get_layout();

        for(auto iterator = layout->popup_list.rbegin();iterator != layout->popup_list.rend();iterator++)
        {
            if(contains(iterator->rectangle))
            {
                return iterator->item.get();
            }
        }

        auto owner = get_runtime().get_owning_window(*this);
        return (owner && contains(owner->get_menu_rectangle())) ? this : nullptr;
    }

    bool menubar::can_scroll_item_list(double left, double top, double direction) const
    {
        auto container = get_scroll_container(left, top);

        if(!container)
        {
            return false;
        }

        auto item_list = get_visible_item_list(*container, false);

        if(item_list.empty())
        {
            return false;
        }

        if(direction < 0.0)
        {
            auto first = first_visible_map.find(container->get_id());
            return (first != first_visible_map.end()) && ((first->second > 0u) && (item_list.size() > 1u));
        }

        auto rectangle = get_item_rectangle(*item_list.back());
        return (rectangle.width <= 0.0) || (rectangle.height <= 0.0);
    }

    void menubar::scroll_item_list(double left, double top, int32_t step)
    {
        auto container = get_scroll_container(left, top);

        if(!container || !can_scroll_item_list(left, top, static_cast<double>(step)))
        {
            return;
        }

        auto item_list = get_visible_item_list(*container, false);
        uint64_t id = container->get_id();
        size_t maximum = item_list.size() - size_t{1u};
        size_t current = min(first_visible_map[id], maximum);
        size_t distance = static_cast<size_t>(abs(static_cast<int64_t>(step)));
        first_visible_map[id] = (step < 0) ? (current - min(current, distance)) : (current + min(maximum - current, distance));
        highlighted = 0u;
        size_t depth = 0u;

        if(auto branch = ranges::find(open_path, id); branch != open_path.end())
        {
            depth = static_cast<size_t>(branch - open_path.begin()) + size_t{1u};
        }

        close_branch(depth);
    }

    void menubar::select_item(menuitem &item)
    {
        highlighted = item.get_id();
        auto owner = dynamic_cast<menu_container *>(item.get_parent());

        if(owner)
        {
            auto rectangle = get_item_rectangle(item);

            if((rectangle.width <= 0.0) || (rectangle.height <= 0.0))
            {
                auto visible_item_list = get_visible_item_list(*owner, false);

                auto found = ranges::find_if(visible_item_list, [&item](const auto &entry)
                {
                    return entry.get() == &item;
                });

                if(found != visible_item_list.end())
                {
                    first_visible_map[owner->get_id()] = static_cast<size_t>(distance(visible_item_list.begin(), found));
                }
            }
        }

        invalidate();
    }

    void menubar::close_branch(size_t depth)
    {
        vector<shared_ptr<menuitem>> removed;

        while(open_path.size() > depth)
        {
            if(auto item = opened_item_map[open_path.back()])
            {
                removed.push_back(move(item));
            }

            opened_item_map.erase(open_path.back());
            open_path.pop_back();
        }

        revision++;
        invalidate();
        exception_ptr failure;

        for(const auto &item : removed)
        {
            try
            {
                get_runtime().emit_event(*item, control_input_type_t::none, item->on_closed);
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
    }

    void menubar::open_item(menuitem &item, bool select_first)
    {
        if(!get_is_available(item) || !begin_menu())
        {
            return;
        }

        auto retained = get_item_by_id(item.get_id());

        if(!retained)
        {
            return;
        }

        vector<uint64_t> parent_path;
        auto menu_parent = dynamic_cast<menuitem *>(item.get_parent());

        while(menu_parent)
        {
            parent_path.push_back(menu_parent->get_id());
            menu_parent = dynamic_cast<menuitem *>(menu_parent->get_parent());
        }

        reverse(parent_path.begin(), parent_path.end());
        size_t common = 0u;

        while(((common < parent_path.size()) && (common < open_path.size())) && (parent_path[common] == open_path[common]))
        {
            common++;
        }

        if(common != parent_path.size())
        {
            return;
        }

        bool already_open = (open_path.size() > common) && (open_path[common] == item.get_id());
        uint64_t expected_branch = revision + uint64_t{1u};
        close_branch(already_open ? (common + 1u) : common);

        if((!menu_mode || (revision != expected_branch)) || !get_is_available(item))
        {
            return;
        }

        select_item(item);

        if(!already_open && !item.get_control_list().is_empty())
        {
            uint64_t expected = revision;

            try
            {
                get_runtime().emit_event(item, control_input_type_t::none, item.on_opening);
            }
            catch(...)
            {
                close();
                throw;
            }

            if((!menu_mode || (revision != expected)) || !get_is_available(item))
            {
                return;
            }

            if(item.get_control_list().is_empty())
            {
                return;
            }

            opened_item_map[item.get_id()] = retained;
            open_path.push_back(item.get_id());
            revision++;
            invalidate();
        }

        if(select_first && get_is_submenu_open(item))
        {
            auto child_list = get_visible_item_list(item, true);

            if(!child_list.empty())
            {
                select_item(*child_list.front());
            }
        }
    }

    void menubar::open()
    {
        keyboard_navigation = true;
        auto retained_bar = weak_from_this().lock();

        if(begin_menu())
        {
            auto visible_item_list = get_visible_item_list(*this, true);

            if(!visible_item_list.empty())
            {
                select_item(*visible_item_list.front());
            }
        }
    }

    void menubar::close(bool restore_focus)
    {
        if(!menu_mode && open_path.empty())
        {
            return;
        }

        auto retained = weak_from_this().lock();
        vector<shared_ptr<menuitem>> removed;

        for(auto id : open_path)
        {
            if(auto item = opened_item_map[id])
            {
                removed.push_back(move(item));
            }
        }

        open_path.clear();
        opened_item_map.clear();
        highlighted = 0u;
        menu_mode = false;
        revision++;
        uint64_t focus_target = exchange(previous_focus, 0u);
        invalidate();
        exception_ptr failure;
        auto surface = get_runtime().get_owning_window(*this);
        bool pending = get_runtime().pending_focus == get_id();
        bool selected = get_runtime().focus == get_id();

        if((restore_focus && (selected || pending)) && (surface && (get_runtime().active == surface->get_id())))
        {
            auto target = get_runtime().get_widget(focus_target);

            try
            {
                get_runtime().set_focus((target && get_runtime().is_interactable(*target)) ? focus_target : uint64_t{0u});
            }
            catch(...)
            {
                failure = current_exception();
            }
        }
        else if(pending)
        {
            get_runtime().pending_focus = 0u;
        }

        for(auto iterator = removed.rbegin();iterator != removed.rend();iterator++)
        {
            try
            {
                get_runtime().emit_event(*(*iterator), control_input_type_t::none, (*iterator)->on_closed);
            }
            catch(...)
            {
                if(!failure)
                {
                    failure = current_exception();
                }
            }
        }

        try
        {
            get_runtime().emit_event(*this, control_input_type_t::none, on_closed);
        }
        catch(...)
        {
            if(!failure)
            {
                failure = current_exception();
            }
        }

        if(failure)
        {
            rethrow_exception(failure);
        }
    }

    void menubar::invoke_item(menuitem &item)
    {
        auto retained_bar = weak_from_this().lock();
        auto retained = get_item_by_id(item.get_id());

        if(!retained || !get_is_available(item))
        {
            return;
        }

        if(!item.get_control_list().is_empty())
        {
            bool header = item.get_parent() == this;

            if(header && get_is_submenu_open(item))
            {
                close();
                return;
            }

            open_item(item, false);
            return;
        }

        close();

        if(!get_is_available(item))
        {
            return;
        }

        if(item.get_checkable())
        {
            item.set_checked(!item.get_checked());
        }

        if(get_is_available(item))
        {
            get_runtime().emit_event(item, control_input_type_t::click, item.on_click);
        }
    }

    void menubar::hover_item(menuitem &item)
    {
        keyboard_navigation = false;
        auto retained_bar = weak_from_this().lock();

        if(!get_is_available(item))
        {
            return;
        }

        if(menu_mode)
        {
            for(const auto &[hand, pointer] : get_runtime().pointer_map)
            {
                if(pointer.capture)
                {
                    auto pressed = dynamic_pointer_cast<menuitem>(get_runtime().get_widget(pointer.capture->control));

                    if(pressed && (pressed->get_menubar() == this))
                    {
                        return;
                    }
                }

                if((pointer.down && pointer.hover) && (pointer.hover->control == item.get_id()))
                {
                    return;
                }
            }

            open_item(item, false);
        }
    }

    bool menubar::handle_key(const u32string &key, bool shift, bool ctrl, bool alt, bool meta)
    {
        auto retained_bar = weak_from_this().lock();
        auto surface = get_runtime().get_owning_window(*this);

        if((!surface || !get_visible()) || (!get_enabled() || !get_runtime().is_interactable(*surface)))
        {
            return false;
        }

        auto key_type = parse_keyboard_key(key);
        auto normalized = get_normalized_key(key);
        static constexpr array EDITOR_KEY_LIST{keyboard_key_t::backspace, keyboard_key_t::delete_key, keyboard_key_t::insert, keyboard_key_t::left, keyboard_key_t::right, keyboard_key_t::up, keyboard_key_t::down, keyboard_key_t::home, keyboard_key_t::end, keyboard_key_t::page_up, keyboard_key_t::page_down, keyboard_key_t::enter, keyboard_key_t::tab, keyboard_key_t::escape, keyboard_key_t::space};
        bool editor_key = ranges::find(EDITOR_KEY_LIST, key_type) != EDITOR_KEY_LIST.end();
        bool editor_character = (normalized.size() == 1u) && (u32string_view(U"acvxzy").find(normalized.front()) != u32string_view::npos);
        auto focused = get_runtime().get_widget(get_runtime().get_input_focus());

        if((!menu_mode && ((focused && focused->get_editor()) && get_runtime().is_interactable(*focused))) && (get_runtime().get_owning_window(*focused) == surface))
        {
            if((!alt && !meta) && (editor_key || (ctrl && editor_character)))
            {
                return false;
            }
        }

        if(((ctrl || alt) || meta) || (!menu_mode && (key_type != keyboard_key_t::unknown)))
        {
            auto pending = get_visible_item_list(*this, false);

            while(!pending.empty())
            {
                auto item = pending.back();
                pending.pop_back();

                if(!get_is_available(*item))
                {
                    continue;
                }

                if((item->get_control_list().is_empty() && !item->get_shortcut().empty()) && get_shortcut_matches(item->get_shortcut(), key, shift, ctrl, alt, meta))
                {
                    invoke_item(*item);
                    return true;
                }

                auto child_list = get_visible_item_list(*item, false);
                pending.insert(pending.end(), child_list.begin(), child_list.end());
            }
        }

        if(((key_type == keyboard_key_t::f10) && !ctrl) && (!alt && !meta))
        {
            if(menu_mode)
            {
                close();
            }
            else
            {
                open();
            }

            return true;
        }

        if(((alt && !ctrl) && !meta) && (normalized.size() == 1u))
        {
            for(const auto &item : get_visible_item_list(*this, true))
            {
                if(get_mnemonic(item->get_text()) == normalized.front())
                {
                    invoke_item(*item);
                    return true;
                }
            }
        }

        if(!menu_mode)
        {
            return false;
        }

        keyboard_navigation = true;
        invalidate();
        auto current = get_item_by_id(highlighted);

        if(key_type == keyboard_key_t::escape)
        {
            if(open_path.empty())
            {
                close();
            }
            else
            {
                auto menu_parent = get_item_by_id(open_path.back());
                close_branch(open_path.size() - 1u);

                if(menu_parent)
                {
                    select_item(*menu_parent);
                }
            }

            return true;
        }

        if(key_type == keyboard_key_t::tab)
        {
            close();
            return false;
        }

        if(((key_type == keyboard_key_t::enter) || (key_type == keyboard_key_t::space)) && current)
        {
            invoke_item(*current);
            return true;
        }

        if((key_type == keyboard_key_t::left) || (key_type == keyboard_key_t::right))
        {
            if((((key_type == keyboard_key_t::right) && current) && (current->get_parent() != this)) && !current->get_control_list().is_empty())
            {
                open_item(*current, true);
                return true;
            }

            if((key_type == keyboard_key_t::left) && (open_path.size() > 1u))
            {
                auto menu_parent = get_item_by_id(open_path.back());
                close_branch(open_path.size() - 1u);

                if(menu_parent)
                {
                    select_item(*menu_parent);
                }

                return true;
            }

            auto header_list = get_visible_item_list(*this, true);

            if(!header_list.empty())
            {
                uint64_t root_id = open_path.empty() ? highlighted : open_path.front();

                auto found = ranges::find_if(header_list, [root_id](const auto &entry)
                {
                    return entry->get_id() == root_id;
                });

                size_t index = (found == header_list.end()) ? 0u : static_cast<size_t>(distance(header_list.begin(), found));
                index = (key_type == keyboard_key_t::left) ? ((index == 0u) ? (header_list.size() - 1u) : (index - 1u)) : ((index + 1u) % header_list.size());
                bool was_expanded = !open_path.empty();
                close_branch(0u);
                select_item(*header_list[index]);

                if(was_expanded)
                {
                    open_item(*header_list[index], true);
                }
            }

            return true;
        }

        if((((key_type == keyboard_key_t::up) || (key_type == keyboard_key_t::down)) || (key_type == keyboard_key_t::home)) || (key_type == keyboard_key_t::end))
        {
            if(open_path.empty())
            {
                if(current && !current->get_control_list().is_empty())
                {
                    open_item(*current, true);
                }

                return true;
            }

            auto menu_parent = get_item_by_id(open_path.back());
            auto child_list = menu_parent ? get_visible_item_list(*menu_parent, true) : vector<shared_ptr<menuitem>>{};

            if(!child_list.empty())
            {
                auto found = ranges::find(child_list, current);
                size_t index = (found == child_list.end()) ? 0u : static_cast<size_t>(distance(child_list.begin(), found));

                if(key_type == keyboard_key_t::home)
                {
                    index = 0u;
                }
                else if(key_type == keyboard_key_t::end)
                {
                    index = child_list.size() - 1u;
                }
                else if(found != child_list.end())
                {
                    index = (key_type == keyboard_key_t::up) ? ((index == 0u) ? (child_list.size() - 1u) : (index - 1u)) : ((index + 1u) % child_list.size());
                }

                select_item(*child_list[index]);
            }

            return true;
        }

        if(((normalized.size() == 1u) && !ctrl) && !meta)
        {
            const menu_container *owner = this;
            auto menu_parent = open_path.empty() ? nullptr : get_item_by_id(open_path.back());

            if(menu_parent)
            {
                owner = menu_parent.get();
            }

            for(const auto &item : get_visible_item_list(*owner, true))
            {
                if(get_mnemonic(item->get_text()) == normalized.front())
                {
                    invoke_item(*item);
                    break;
                }
            }
        }

        return true;
    }

    void menubar::notify_structure_changed()
    {
        auto retained_bar = weak_from_this().lock();
        layout_cache.reset();
        invalidate();

        for(auto id : open_path)
        {
            auto item = get_item_by_id(id);

            if((!item || !get_is_available(*item)) || item->get_control_list().is_empty())
            {
                close();
                return;
            }
        }

        if(highlighted && !get_item_by_id(highlighted))
        {
            highlighted = 0u;
        }
    }

    void menubar::render_row(render_context &context, const row_t &row) const
    {
        const auto &item = *row.item;
        auto rectangle = row.rectangle;
        context.push_clip(rectangle);

        if(item.get_separator())
        {
            double top = rectangle.top + (rectangle.height * 0.5);
            context.draw_line(rectangle.left + TEXT_PADDING, top, max(rectangle.left + TEXT_PADDING, (rectangle.left + rectangle.width) - TEXT_PADDING), top, render_style::ITEM_LIST_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
            context.pop_clip();
            return;
        }

        bool row_enabled = get_enabled() && item.get_enabled();
        bool highlighted_row = (menu_mode && keyboard_navigation) ? (highlighted == item.get_id()) : context.is_hovered(item);

        if(row_enabled && highlighted_row)
        {
            context.fill(rectangle, render_style::HOVERED_ITEM_BACKGROUND_COLOR);
        }

        uint32_t color = row_enabled ? render_style::TEXT_FOREGROUND_COLOR : render_style::get_disabled_color(render_style::TEXT_FOREGROUND_COLOR);
        double left = rectangle.left + TEXT_PADDING;

        if(item.get_icon())
        {
            double extent = min(ICON_EXTENT, rectangle.height);
            context.draw_image(*item.get_icon(), {left, rectangle.top + ((rectangle.height - extent) * 0.5), min(extent, max(0.0, rectangle.width - TEXT_PADDING)), extent});
        }
        else if(!row.header && item.get_checked())
        {
            context.draw_text(U"\u2713", font, {left, rectangle.top, min(ICON_EXTENT, rectangle.width), rectangle.height}, color, true);
        }

        if(!row.header || item.get_icon())
        {
            left += ICON_EXTENT;
        }

        double right = max(left, (rectangle.left + rectangle.width) - TEXT_PADDING);

        if(!row.header)
        {
            right = max(left, right - ICON_EXTENT);

            if(!item.get_control_list().is_empty())
            {
                context.draw_text(U"\u25b6", font, {right, rectangle.top, ICON_EXTENT, rectangle.height}, color, true);
            }

            if(!item.get_shortcut().empty())
            {
                double width = min(get_text_width(item.get_shortcut()), max(0.0, right - left));
                context.draw_text(item.get_shortcut(), font, {right - width, rectangle.top, width, rectangle.height}, color);
                right = max(left, (right - width) - TEXT_PADDING);
            }
        }

        const auto &TEXT = item.get_text();
        context.draw_text(get_label(TEXT), font, {left, rectangle.top, max(0.0, right - left), rectangle.height}, color);
        uint64_t alt_window = get_runtime().get_menu_alt_window();
        auto owner = (alt_window != 0u) ? get_runtime().get_owning_window(*this) : nullptr;

        if((menu_mode && keyboard_navigation) || (owner && (owner->get_id() == alt_window)))
        {
            auto index = get_mnemonic_index(TEXT);

            if(index != u32string::npos)
            {
                double start = left + get_text_width(get_label(TEXT.substr(0u, index - 1u)));
                double end = min(right, start + get_text_width(TEXT.substr(index, 1u)));
                double top = min((rectangle.top + rectangle.height) - 1.0, rectangle.top + ((rectangle.height + static_cast<double>(font.size)) * 0.5));

                if(start < end)
                {
                    context.draw_line(start, top, end, top, color, 1.0);
                }
            }
        }

        context.pop_clip();
    }

    void menubar::render(render_context &context) const
    {
        auto surface = get_runtime().get_owning_window(*this);

        if(!surface || !get_visible())
        {
            return;
        }

        auto rectangle = surface->get_menu_rectangle();
        context.push_clip(rectangle);
        context.fill(rectangle, get_background_color());
        auto layout = get_layout();

        for(const auto &row : layout->row_list)
        {
            if(row.header)
            {
                render_row(context, row);
            }
        }

        context.pop_clip();
    }

    void menubar::render_overlay(render_context &context) const
    {
        auto layout = get_layout();

        for(const auto &popup : layout->popup_list)
        {
            context.push_clip(popup.rectangle);
            context.fill(popup.rectangle, get_background_color());

            for(const auto &row : layout->row_list)
            {
                if(!row.header && (row.item->get_parent() == popup.item.get()))
                {
                    render_row(context, row);
                }
            }

            context.outline(popup.rectangle, render_style::ITEM_LIST_OUTLINE_COLOR);
            context.pop_clip();
        }
    }

    void menubar::set_visible(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(auto surface = dynamic_cast<window *>(get_parent()); surface && value)
        {
            surface->validate_menu_height(row_height);
        }

        if(!value)
        {
            close(false);
        }

        container_control::set_visible(value);
    }

    void menubar::set_enabled(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(!value)
        {
            close(false);
        }

        container_control::set_enabled(value);
    }
}