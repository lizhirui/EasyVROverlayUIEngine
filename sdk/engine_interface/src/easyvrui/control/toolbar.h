#pragma once

#include "container_control.h"
#include "toolbar_button_collection.h"
#include "event/event_container.h"
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    class toolbar : public container_control
    {
        private:
            friend class toolbar_button_collection;
            class implementation;
            toolbar_button_collection button_list;
            std::unique_ptr<implementation> state;

        protected:
            ENGINE_INTERFACE_API control_collection &get_control_list() override;
            ENGINE_INTERFACE_API const control_collection &get_control_list() const override;
            ENGINE_INTERFACE_API void validate_control(const control &item) const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_control_rectangle(const control &item, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API bool is_control_active(const control &item) const override;
            ENGINE_INTERFACE_API std::vector<control *> get_active_control_list() const override;

        public:
            event_container<event_args_t> on_spacing_changed;
            event_container<event_args_t> on_tool_size_changed;

            ENGINE_INTERFACE_API explicit toolbar(const u32string &name);
            ENGINE_INTERFACE_API ~toolbar() override;
            ENGINE_INTERFACE_API toolbar_button_collection &get_button_list();
            ENGINE_INTERFACE_API const toolbar_button_collection &get_button_list() const;
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual size_t get_tool_size() const;
            ENGINE_INTERFACE_API virtual void set_tool_size(size_t value);
            ENGINE_INTERFACE_API virtual double get_spacing() const;
            ENGINE_INTERFACE_API virtual void set_spacing(double value);
    };
}