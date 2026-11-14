#include "toolbar.h"
#include "toolseparator.h"
#include "toolbutton.h"
#include "common/error.h"
#include "render/render_context.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <string_view>

namespace easyvr
{
    using namespace std;

    toolbar::toolbar(const u32string &name) : container_control(name, U"toolbar"), button_list(*this)
    {
    }

    void toolbar::dispose()
    {
        if(get_disposed())
        {
            return;
        }

        auto retained = weak_from_this().lock();
        button_list.clear();
        container_control::dispose();
    }

    void toolbar::refresh_button(toolbar_button &item)
    {
        auto retained = dynamic_pointer_cast<toolbar_button>(item.weak_from_this().lock());

        if((item.owner != this) || !retained)
        {
            return;
        }

        auto change = get_change_guard();
        bool has_separator = dynamic_cast<toolseparator *>(item.render_node.get()) != nullptr;

        if(item.render_node && (has_separator != item.separator))
        {
            auto previous = move(item.render_node);

            if(get_control_list().contains(*previous))
            {
                get_control_list().remove(*previous);
            }

            if(item.owner != this)
            {
                return;
            }
        }

        if(!item.render_node)
        {
            if(item.separator)
            {
                item.render_node = make_shared<toolseparator>(item.get_name());
            }
            else
            {
                auto node = make_shared<toolbutton>(item.get_name());
                weak_ptr<toolbar_button> weak_item = retained;

                node->on_click += [weak_item](control_base &source, event_data_t &event)
                {
                    auto current = weak_item.lock();

                    if((!current || (current->owner == nullptr)) || ((current->render_node.get() != &source) || (current->separator || !current->enabled)))
                    {
                        return;
                    }

                    event_data_t forwarded{*current, event.data, event.name};
                    current->on_click.call(*current, forwarded);
                    event.data = move(forwarded.data);
                    event.name = move(forwarded.name);
                };

                item.render_node = move(node);
            }

            get_control_list().insert(button_list.get_index(item), item.render_node);
        }

        auto node = item.render_node;

        if(!node || (item.owner != this))
        {
            return;
        }

        node->set_enabled(item.enabled && !item.separator);

        if(auto button = dynamic_cast<toolbutton *>(node.get()))
        {
            button->set_icon_source(item.icon);
            button->set_tooltip_text(item.tooltip_text);
        }

        invalidate();
    }

    void toolbar::render(render_context &context) const
    {
        context.fill(context.get_rectangle(*this), get_background_color());
    }

    size_t toolbar::get_tool_size() const
    {
        return tool_size;
    }

    void toolbar::set_tool_size(size_t value)
    {
        REQUIRE(value > 0u, error_key_t::property_type_mismatch, "tool_size");
        auto change = get_change_guard();
        tool_size = value;
    }

    double toolbar::get_spacing() const
    {
        return spacing;
    }

    void toolbar::set_spacing(double value)
    {
        REQUIRE(isfinite(value) && (value >= 0.0), error_key_t::property_type_mismatch, "spacing");
        auto change = get_change_guard();
        spacing = value;
    }

    optional<rectangle_t> toolbar::get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const
    {
        if(!contains_child(child))
        {
            return {};
        }

        rectangle_t empty{rectangle.left, rectangle.top, 0u, 0u};
        uint64_t extent = static_cast<uint64_t>(tool_size);

        if(!child.get_visible() || (extent > rectangle.height))
        {
            return empty;
        }

        uint64_t offset = 0u;

        for(auto item : get_control_list().get_item_list())
        {
            if(!item->get_visible() || item->get_disposed())
            {
                continue;
            }

            uint64_t width = dynamic_cast<const toolseparator *>(item) ? min(extent, toolseparator::WIDTH) : extent;

            if(width > (rectangle.width - offset))
            {
                return empty;
            }

            if(item == &child)
            {
                uint64_t vertical = (rectangle.height - extent) / uint64_t{2u};

                if((offset > (numeric_limits<uint64_t>::max() - rectangle.left)) || (vertical > (numeric_limits<uint64_t>::max() - rectangle.top)))
                {
                    return empty;
                }

                return rectangle_t{rectangle.left + offset, rectangle.top + vertical, width, extent};
            }

            offset += width;
            double gap = ceil(spacing);

            if(gap >= static_cast<double>(rectangle.width - offset))
            {
                return empty;
            }

            offset += static_cast<uint64_t>(gap);
        }

        return empty;
    }

    vector<control *> toolbar::get_active_child_list() const
    {
        vector<control *> result;

        for(auto child : get_control_list().get_item_list())
        {
            if(is_child_active(*child))
            {
                result.push_back(child);
            }
        }

        return result;
    }

    bool toolbar::is_child_active(const control &child) const
    {
        auto rectangle = get_managed_child_rectangle(child, get_rect());
        return rectangle && ((rectangle->width > 0u) && (rectangle->height > 0u));
    }

    void toolbar::get_property_container(property_container &result) const
    {
        container_control::get_property_container(result);

        visit_property_table([&](u32string_view name, auto getter, auto)
        {
            get_registered_property(*this, result, name, getter);
        });
    }

    void toolbar::process_property_change(event_data_t &event)
    {
        container_control::process_property_change(event);
        const auto &key = event.data.get_property<u32string>(U"property");

        if(key == U"spacing")
        {
            on_spacing_changed.call(*this, event);
        }

        if(key == U"tool_size")
        {
            on_tool_size_changed.call(*this, event);
        }
    }

    void toolbar::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        container_control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, name, getter, setter);
            });
        });
    }
}