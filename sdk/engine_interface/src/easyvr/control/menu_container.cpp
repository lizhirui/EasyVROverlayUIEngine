#include "menu_container.h"
#include "menuitem.h"
#include "menubar.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace easyvr
{
    using namespace std;

    menu_container::menu_container(const u32string &name, const u32string &type) : container_control(name, type), item_list(*this)
    {
    }

    menubar *menu_container::get_menubar() const
    {
        auto current = const_cast<control_base *>(static_cast<const control_base *>(this));

        while(current)
        {
            if(auto bar = dynamic_cast<menubar *>(current))
            {
                return bar;
            }

            current = current->get_parent();
        }

        return nullptr;
    }

    void menu_container::notify_menu_changed()
    {
        invalidate();

        if(auto bar = get_menubar())
        {
            bar->notify_structure_changed();
        }
    }

    vector<control *> menu_container::get_child_list() const
    {
        vector<control *> result;

        for(auto item : item_list.get_item_list())
        {
            result.push_back(item);
        }

        return result;
    }

    vector<control *> menu_container::get_active_child_list() const
    {
        if(auto item = dynamic_cast<const menuitem *>(this))
        {
            auto bar = get_menubar();

            if(!bar || !bar->get_is_submenu_open(*item))
            {
                return {};
            }
        }

        return get_child_list();
    }

    bool menu_container::contains_child(const control &child) const
    {
        auto item = dynamic_cast<const menuitem *>(&child);
        return item && item_list.contains(*item);
    }

    bool menu_container::contains_child(const u32string &name) const
    {
        return item_list.contains(name);
    }

    size_t menu_container::get_child_count() const
    {
        return item_list.get_size();
    }

    control &menu_container::get_child(size_t index) const
    {
        return item_list[index];
    }

    control &menu_container::get_child(const u32string &name) const
    {
        return item_list[name];
    }

    size_t menu_container::get_child_index(const control &child) const
    {
        auto item = dynamic_cast<const menuitem *>(&child);
        REQUIRE(item != nullptr, error_key_t::control_required);
        return item_list.get_index(*item);
    }

    void menu_container::insert_child(size_t index, control &child, const u32string &text)
    {
        auto item = dynamic_cast<menuitem *>(&child);
        REQUIRE(item != nullptr, error_key_t::control_required);

        if(!text.empty())
        {
            item->set_text(text);
        }

        item_list.insert(index, *item);
    }

    void menu_container::insert_child(size_t index, shared_ptr<control> child, const u32string &text)
    {
        auto item = dynamic_pointer_cast<menuitem>(child);
        REQUIRE(item != nullptr, error_key_t::control_required);

        if(!text.empty())
        {
            item->set_text(text);
        }

        item_list.insert(index, move(item));
    }

    shared_ptr<control> menu_container::remove_child(control &child)
    {
        auto item = dynamic_cast<menuitem *>(&child);
        REQUIRE(item != nullptr, error_key_t::control_required);
        return item_list.remove(*item);
    }

    void menu_container::clear_child_list()
    {
        item_list.clear();
    }

    void menu_container::set_child_text(control &child, const u32string &text)
    {
        REQUIRE(contains_child(child), error_key_t::control_not_in_container);
        static_cast<menuitem &>(child).set_text(text);
    }

    const u32string &menu_container::get_child_collection_name() const
    {
        static const u32string ITEM_NAME = U"item_list";
        static const u32string SUBMENU_NAME = U"submenu";
        return dynamic_cast<const menuitem *>(this) ? SUBMENU_NAME : ITEM_NAME;
    }

    const u32string &menu_container::get_child_reference_name() const
    {
        static const u32string REFERENCE_NAME = U"menuitem";
        return REFERENCE_NAME;
    }

    optional<u32string> menu_container::get_child_text(const control &child) const
    {
        REQUIRE(contains_child(child), error_key_t::control_not_in_container);
        return static_cast<const menuitem &>(child).get_text();
    }

    bool menu_container::is_child_active(const control &child) const
    {
        if(!contains_child(child))
        {
            return false;
        }

        auto menu_parent = dynamic_cast<const menuitem *>(this);
        auto bar = get_menubar();
        return !menu_parent || (bar && bar->get_is_submenu_open(*menu_parent));
    }

    optional<rectangle_t> menu_container::get_managed_child_rectangle(const control &child, const rectangle_t &) const
    {
        if(!contains_child(child))
        {
            return {};
        }

        auto bar = get_menubar();

        if(!bar)
        {
            return rectangle_t{0u, 0u, 0u, 0u};
        }

        auto rectangle = bar->get_item_rectangle(static_cast<const menuitem &>(child));

        auto convert = [](double value)
        {
            if(value >= static_cast<double>(numeric_limits<uint64_t>::max()))
            {
                return numeric_limits<uint64_t>::max();
            }

            return static_cast<uint64_t>(max(0.0, floor(value)));
        };

        return rectangle_t{convert(rectangle.left), convert(rectangle.top), convert(rectangle.width), convert(rectangle.height)};
    }

    void menu_container::render(render_context &) const
    {
    }

    void menu_container::render_overlay(render_context &) const
    {
    }
}