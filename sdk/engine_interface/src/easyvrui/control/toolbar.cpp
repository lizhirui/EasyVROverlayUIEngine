#include "toolbar.h"
#include "easyvrui/common/require.h"
#include "toolbar_button.h"
#include "scrollpanel.h"
#include "common/error.h"
#include "render/render_context.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;

    class toolbar::implementation
    {
        private:
            friend class toolbar;
            static constexpr size_t DEFAULT_TOOL_SIZE = 40u;
            static constexpr double DEFAULT_SPACING = 6.0;
            size_t tool_size = DEFAULT_TOOL_SIZE;
            double spacing = DEFAULT_SPACING;

        public:
            implementation() = default;
    };

    toolbar::toolbar(const u32string &name) : container_control(name, U"toolbar"), button_list(*this), state(make_unique<implementation>())
    {
    }

    control_collection &toolbar::get_control_list()
    {
        return container_control::get_control_list();
    }

    const control_collection &toolbar::get_control_list() const
    {
        return container_control::get_control_list();
    }

    toolbar_button_collection &toolbar::get_button_list()
    {
        return button_list;
    }

    const toolbar_button_collection &toolbar::get_button_list() const
    {
        return button_list;
    }

    toolbar::~toolbar() = default;

    bool toolbar::is_focusable() const
    {
        return false;
    }

    void toolbar::validate_control(const control &item) const
    {
        container_control::validate_control(item);
        REQUIRE(dynamic_cast<const toolbar_button *>(&item) != nullptr, error_key_t::property_type_mismatch);
    }

    void toolbar::render(render_context &context) const
    {
        context.fill(context.get_rectangle(*this), get_background_color());
    }

    size_t toolbar::get_tool_size() const
    {
        return state->tool_size;
    }

    void toolbar::set_tool_size(size_t value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE(value > 0u, error_key_t::property_type_mismatch, "tool_size");
        auto previous = state->tool_size;
        state->tool_size = value;
        notify_property_changed(U"tool_size", previous, state->tool_size, &on_tool_size_changed);
    }

    double toolbar::get_spacing() const
    {
        return state->spacing;
    }

    void toolbar::set_spacing(double value)
    {
        auto retained_owner = get_retained_owner();
        REQUIRE(isfinite(value) && (value >= 0.0), error_key_t::property_type_mismatch, "spacing");
        auto previous = state->spacing;
        state->spacing = value;
        notify_property_changed(U"spacing", previous, state->spacing, &on_spacing_changed);
    }

    optional<rectangle_t> toolbar::get_managed_control_rectangle(const control &child, const rectangle_t &rectangle) const
    {
        if(!get_control_list().contains(child))
        {
            return {};
        }

        rectangle_t empty{rectangle.left, rectangle.top, 0u, 0u};
        uint64_t extent = static_cast<uint64_t>(state->tool_size);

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

            const auto &entry = dynamic_cast<const toolbar_button &>(*item);
            uint64_t width = entry.get_layout_width(extent);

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
            double gap = ceil(state->spacing);

            if(gap >= static_cast<double>(rectangle.width - offset))
            {
                return empty;
            }

            offset += static_cast<uint64_t>(gap);
        }

        return empty;
    }

    bool toolbar::is_control_active(const control &child) const
    {
        auto bounds = scrollpanel::get_unclipped_rectangle(*this);
        auto rectangle = get_managed_control_rectangle(child, {0u, 0u, static_cast<uint64_t>(bounds.width), static_cast<uint64_t>(bounds.height)});
        return rectangle && ((rectangle->width > 0u) && (rectangle->height > 0u));
    }

    vector<control *> toolbar::get_active_control_list() const
    {
        vector<control *> result;

        for(auto child : get_control_list().get_item_list())
        {
            if(is_control_active(*child))
            {
                result.push_back(child);
            }
        }

        return result;
    }
}