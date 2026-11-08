#include "tabcontrol.h"
#include "tabpage.h"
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

namespace easyvr
{
    using namespace std;

    tabcontrol::tabcontrol(const u32string &name) : container_control(name, U"tabcontrol"), tabpage_list(*this)
    {
    }

    void tabcontrol::handle_page_inserted(size_t index)
    {
        auto change = get_change_guard();

        if(selected_index == NO_SELECTION_INDEX)
        {
            selected_index = 0;
        }
        else if(index <= static_cast<size_t>(selected_index))
        {
            selected_index++;
        }
    }

    void tabcontrol::handle_page_removed(size_t index)
    {
        auto change = get_change_guard();

        if(tabpage_list.is_empty())
        {
            selected_index = NO_SELECTION_INDEX;
        }
        else if(index < static_cast<size_t>(selected_index))
        {
            selected_index--;
        }
        else if(index == static_cast<size_t>(selected_index))
        {
            selected_index = static_cast<int64_t>(min(index, tabpage_list.get_size() - size_t{1u}));
        }
    }

    void tabcontrol::handle_page_list_cleared()
    {
        auto change = get_change_guard();
        selected_index = NO_SELECTION_INDEX;
    }

    int64_t tabcontrol::get_selected_index() const
    {
        return selected_index;
    }

    void tabcontrol::set_selected_index(int64_t value)
    {
        auto change = get_change_guard();
        REQUIRE((value >= NO_SELECTION_INDEX) && (value < static_cast<int64_t>(tabpage_list.get_size())), error_key_t::selected_tab_index_out_of_range);
        selected_index = value;
    }

    tabpage *tabcontrol::get_selected_page() const
    {
        return (selected_index == NO_SELECTION_INDEX) ? nullptr : &tabpage_list.get_page(static_cast<size_t>(selected_index));
    }

    tab_position_t tabcontrol::get_tab_position() const
    {
        return tab_position;
    }

    void tabcontrol::set_tab_position(tab_position_t value)
    {
        auto change = get_change_guard();
        tab_position = value;
    }

    uint64_t tabcontrol::get_tab_size() const
    {
        return tab_size;
    }

    void tabcontrol::set_tab_size(uint64_t value)
    {
        auto change = get_change_guard();
        REQUIRE(value > 0u, error_key_t::positive_tab_size_required);
        tab_size = value;
    }

    const font_t &tabcontrol::get_tab_font() const
    {
        return tab_font;
    }

    void tabcontrol::set_tab_font(const font_t &value)
    {
        auto change = get_change_guard();
        REQUIRE(!value.family.empty() && (value.family.find(U'\0') == u32string::npos), error_key_t::tab_font_family_invalid);
        REQUIRE(value.size > 0u, error_key_t::tab_font_size_invalid);
        tab_font = value;
    }

    uint32_t tabcontrol::get_tab_foreground_color() const
    {
        return tab_foreground_color;
    }

    void tabcontrol::set_tab_foreground_color(uint32_t value)
    {
        auto change = get_change_guard();
        tab_foreground_color = value;
    }

    uint32_t tabcontrol::get_tab_background_color() const
    {
        return tab_background_color;
    }

    void tabcontrol::set_tab_background_color(uint32_t value)
    {
        auto change = get_change_guard();
        tab_background_color = value;
    }

    uint32_t tabcontrol::get_selected_tab_foreground_color() const
    {
        return selected_tab_foreground_color;
    }

    void tabcontrol::set_selected_tab_foreground_color(uint32_t value)
    {
        auto change = get_change_guard();
        selected_tab_foreground_color = value;
    }

    uint32_t tabcontrol::get_selected_tab_background_color() const
    {
        return selected_tab_background_color;
    }

    void tabcontrol::set_selected_tab_background_color(uint32_t value)
    {
        auto change = get_change_guard();
        selected_tab_background_color = value;
    }

    vector<control *> tabcontrol::get_child_list() const
    {
        vector<control *> result;
        result.reserve(tabpage_list.get_size());

        for(const auto &entry : tabpage_list.get_item_list())
        {
            result.push_back(entry.page);
        }

        return result;
    }

    vector<control *> tabcontrol::get_active_child_list() const
    {
        auto selected = get_selected_page();
        return (selected == nullptr) ? vector<control *>{} : vector<control *>{selected};
    }

    bool tabcontrol::contains_child(const control &child) const
    {
        auto page = dynamic_cast<const tabpage *>(&child);
        return (page != nullptr) && tabpage_list.contains(*page);
    }

    bool tabcontrol::contains_child(const u32string &page_name) const
    {
        return tabpage_list.contains(page_name);
    }

    size_t tabcontrol::get_child_count() const
    {
        return tabpage_list.get_size();
    }

    control &tabcontrol::get_child(size_t index) const
    {
        return tabpage_list.get_page(index);
    }

    control &tabcontrol::get_child(const u32string &page_name) const
    {
        return tabpage_list.get_page(page_name);
    }

    size_t tabcontrol::get_child_index(const control &child) const
    {
        auto page = dynamic_cast<const tabpage *>(&child);

        if(page == nullptr)
        {
            fail(error_key_t::tabpage_required);
        }

        return tabpage_list.get_index(*page);
    }

    void tabcontrol::insert_child(size_t index, control &child, const u32string &text)
    {
        auto page = dynamic_cast<tabpage *>(&child);

        if(page == nullptr)
        {
            fail(error_key_t::tabpage_required);
        }

        tabpage_list.insert(index, *page, text);
    }

    void tabcontrol::insert_child(size_t index, std::shared_ptr<control> child, const u32string &text)
    {
        auto page = std::dynamic_pointer_cast<tabpage>(child);
        REQUIRE(page != nullptr, error_key_t::tabpage_required);
        tabpage_list.insert(index, std::move(page), text);
    }

    shared_ptr<control> tabcontrol::remove_child(control &child)
    {
        auto page = dynamic_cast<tabpage *>(&child);

        if(page == nullptr)
        {
            fail(error_key_t::tabpage_required);
        }

        return tabpage_list.remove(*page);
    }

    void tabcontrol::clear_child_list()
    {
        tabpage_list.clear();
    }

    void tabcontrol::set_child_text(control &child, const u32string &text)
    {
        auto change = get_change_guard();
        auto page = dynamic_cast<tabpage *>(&child);

        if(page == nullptr)
        {
            fail(error_key_t::tabpage_required);
        }

        tabpage_list.set_text(*page, text);
    }

    const u32string &tabcontrol::get_child_collection_name() const
    {
        static const u32string COLLECTION_NAME = U"tabpage_list";
        return COLLECTION_NAME;
    }

    const u32string &tabcontrol::get_child_reference_name() const
    {
        static const u32string REFERENCE_NAME = U"page";
        return REFERENCE_NAME;
    }

    optional<u32string> tabcontrol::get_child_text(const control &child) const
    {
        auto page = dynamic_cast<const tabpage *>(&child);

        if((page == nullptr) || !tabpage_list.contains(*page))
        {
            return {};
        }

        return tabpage_list.get_text(*page);
    }

    optional<u32string> tabcontrol::get_selected_child_property_name() const
    {
        return U"selected_page";
    }

    optional<int64_t> tabcontrol::get_collection_selected_index() const
    {
        return selected_index;
    }

    control *tabcontrol::get_selected_child() const
    {
        return get_selected_page();
    }

    bool tabcontrol::is_child_active(const control &child) const
    {
        return contains_child(child) && (get_selected_page() == &child);
    }

    optional<rectangle_t> tabcontrol::get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const
    {
        if(!contains_child(child))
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

    optional<int64_t> tabcontrol::get_selection_index_at(double left, double top, const rectangle_t &rectangle) const
    {
        if(tabpage_list.is_empty())
        {
            return {};
        }

        double size = static_cast<double>(tab_size);
        bool vertical = (tab_position == tab_position_t::left) || (tab_position == tab_position_t::right);
        bool header = false;

        switch(tab_position)
        {
            case tab_position_t::top:
            {
                header = (top >= static_cast<double>(rectangle.top)) && (top < (static_cast<double>(rectangle.top) + size));
                break;
            }

            case tab_position_t::bottom:
            {
                double bottom = static_cast<double>(rectangle.top) + static_cast<double>(rectangle.height);
                header = (top >= (bottom - size)) && (top < bottom);
                break;
            }

            case tab_position_t::left:
            {
                header = (left >= static_cast<double>(rectangle.left)) && (left < (static_cast<double>(rectangle.left) + size));
                break;
            }

            case tab_position_t::right:
            {
                double right = static_cast<double>(rectangle.left) + static_cast<double>(rectangle.width);
                header = (left >= (right - size)) && (left < right);
                break;
            }
        }

        if(!header)
        {
            return {};
        }

        double offset = vertical ? (top - static_cast<double>(rectangle.top)) : (left - static_cast<double>(rectangle.left));
        double extent = static_cast<double>(vertical ? rectangle.height : rectangle.width);

        if(!((offset >= 0.0) && (offset < extent)))
        {
            return {};
        }

        double item_extent = extent / static_cast<double>(tabpage_list.get_size());
        size_t index = min(static_cast<size_t>(offset / item_extent), tabpage_list.get_size() - size_t{1});
        return static_cast<int64_t>(index);
    }

    void tabcontrol::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        size_t count = tabpage_list.get_size();
        bool focus = context.is_focused(*this);

        if(count > 0u)
        {
            bool vertical = (get_tab_position() == tab_position_t::left) || (get_tab_position() == tab_position_t::right);
            double extent = vertical ? rectangle.height : rectangle.width;
            double item_extent = extent / static_cast<double>(count);
            double tab_extent = static_cast<double>(get_tab_size());

            for(size_t index = 0u;index < count;index++)
            {
                render_rectangle_t header;
                double offset = static_cast<double>(index) * item_extent;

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

                if(get_enabled() && context.is_hovered(*this, header))
                {
                    context.fill(header, render_style::HOVER_OVERLAY_COLOR);
                }

                context.draw_text(tabpage_list.get_text(index), get_tab_font(), header, selected ? get_selected_tab_foreground_color() : get_tab_foreground_color(), true);

                if(focus && selected)
                {
                    context.outline(header, render_style::FOCUSED_OUTLINE_COLOR, render_style::FOCUSED_OUTLINE_THICKNESS);
                }
            }
        }

        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR, render_style::NORMAL_OUTLINE_THICKNESS);
    }

    void tabcontrol::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        container_control::get_property_container(result);
    }

    void tabcontrol::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        container_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void tabcontrol::process_property_change(event_data_t &event)
    {
        container_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"selected_index")
        {
            on_selected_index_changed.call(*this, event);
        }

        if(key == U"tab_position")
        {
            on_tab_position_changed.call(*this, event);
        }

        if(key == U"tab_size")
        {
            on_tab_size_changed.call(*this, event);
        }

        if(key == U"tab_font")
        {
            on_tab_font_changed.call(*this, event);
        }

        if(key == U"tab_foreground_color")
        {
            on_tab_foreground_color_changed.call(*this, event);
        }

        if(key == U"tab_background_color")
        {
            on_tab_background_color_changed.call(*this, event);
        }

        if(key == U"selected_tab_foreground_color")
        {
            on_selected_tab_foreground_color_changed.call(*this, event);
        }

        if(key == U"selected_tab_background_color")
        {
            on_selected_tab_background_color_changed.call(*this, event);
        }
    }

    void tabcontrol::process_change_completed(const property_container &previous, const property_container &current)
    {
        container_control::process_change_completed(previous, current);

        if(previous.get_value(U"selected_index") == current.get_value(U"selected_index"))
        {
            return;
        }

        event_data_t event{*this, {}, U"selection_changed"};
        event.data.insert(U"selected", current.get_value(U"selected_index"));
        on_selection_changed.call(*this, event);
    }
}