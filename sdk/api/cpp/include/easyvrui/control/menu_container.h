#pragma once

#include "container_control.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    class menubar;

    class menu_container : public container_control
    {
        private:
            void notify_menu_changed();
            void notify_item_changed(control &child, size_t index, bool added);

        protected:
            ENGINE_INTERFACE_API menu_container(const std::u32string &name, const std::u32string &type);
            ENGINE_INTERFACE_API void validate_control(const control &child) const override;
            ENGINE_INTERFACE_API void notify_control_added(control &child, size_t index) override;
            ENGINE_INTERFACE_API void notify_control_removed(control &child, size_t index) override;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_control_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API std::vector<control *> get_active_control_list() const override;
            ENGINE_INTERFACE_API bool is_control_active(const control &item) const override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<menu_item_event_args_t> on_item_added;
            event_container<menu_item_event_args_t> on_item_removed;

            ENGINE_INTERFACE_API virtual menubar *get_menubar() const;
    };
}