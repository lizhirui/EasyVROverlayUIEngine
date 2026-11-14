#pragma once

#include "container_control.h"
#include "toolbar_button_collection.h"
#include "event/event_container.h"
#include "control_base.h"
#include <cstddef>

namespace easyvr
{
    class toolbar : public container_control
    {
        private:
            friend class toolbar_button;
            friend class toolbar_button_collection;
            size_t tool_size = 40u;
            double spacing = 6.0;

            void refresh_button(toolbar_button &item);

        protected:
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override;

        public:
            event_container<event_data_t &> on_spacing_changed;
            event_container<event_data_t &> on_tool_size_changed;
            toolbar_button_collection button_list;

            ENGINE_INTERFACE_API explicit toolbar(const u32string &name);
            ENGINE_INTERFACE_API void dispose() override;
            ENGINE_INTERFACE_API virtual size_t get_tool_size() const;
            ENGINE_INTERFACE_API virtual void set_tool_size(size_t value);
            ENGINE_INTERFACE_API virtual double get_spacing() const;
            ENGINE_INTERFACE_API virtual void set_spacing(double value);
            ENGINE_INTERFACE_API vector<control *> get_active_child_list() const override;
            ENGINE_INTERFACE_API bool is_child_active(const control &child) const override;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"tool_size", &toolbar::get_tool_size, &toolbar::set_tool_size);
                callback(U"spacing", &toolbar::get_spacing, &toolbar::set_spacing);
            }
    };
}