#include "menu_container.h"
#include "menuitem.h"
#include "menubar.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    menu_container::menu_container(const u32string &name, const u32string &type) : container_control(name, type)
    {
        on_enabled_changed.add([this](control_base &, event_data_t &)
        {
            notify_menu_changed();
        });

        on_visible_changed.add([this](control_base &, event_data_t &)
        {
            notify_menu_changed();
        });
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

    void menu_container::notify_item_changed(control &child, size_t index, bool added)
    {
        auto retained_owner = get_retained_owner();
        event_data_t event{*this, {}, added ? U"item_added" : U"item_removed"};
        event.data.insert(U"menuitem", child.get_id());
        event.data.insert(U"index", static_cast<uint64_t>(index));
        auto &target = added ? on_item_added : on_item_removed;
        exception_ptr failure;

        try
        {
            notify_menu_changed();
        }
        catch(...)
        {
            failure = current_exception();
        }

        try
        {
            if(added)
            {
                container_control::notify_control_added(child, index);
            }
            else
            {
                container_control::notify_control_removed(child, index);
            }
        }
        catch(...)
        {
            if(!failure)
            {
                failure = current_exception();
            }
        }

        try
        {
            target.call(*this, event);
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

    void menu_container::notify_control_added(control &child, size_t index)
    {
        notify_item_changed(child, index, true);
    }

    void menu_container::notify_control_removed(control &child, size_t index)
    {
        notify_item_changed(child, index, false);
    }

    void menu_container::validate_control(const control &child) const
    {
        container_control::validate_control(child);
        REQUIRE(dynamic_cast<const menuitem *>(&child) != nullptr, error_key_t::control_required);
    }

    vector<control *> menu_container::get_active_control_list() const
    {
        if(auto item = dynamic_cast<const menuitem *>(this))
        {
            auto bar = get_menubar();

            if(!bar || !bar->get_is_submenu_open(*item))
            {
                return {};
            }
        }

        return get_control_list().get_item_list();
    }

    bool menu_container::is_control_active(const control &child) const
    {
        if(!get_control_list().contains(child))
        {
            return false;
        }

        auto menu_parent = dynamic_cast<const menuitem *>(this);
        auto bar = get_menubar();
        return !menu_parent || (bar && bar->get_is_submenu_open(*menu_parent));
    }

    optional<rectangle_t> menu_container::get_managed_control_rectangle(const control &child, const rectangle_t &) const
    {
        if(!get_control_list().contains(child))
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