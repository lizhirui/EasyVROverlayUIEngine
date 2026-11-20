#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "control_collection.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace easyvrui
{
    class container_control : public control
    {
        private:
            friend class control_access;
            friend class control_collection;
            friend class ui_runtime;
            friend class scrollpanel;
            mutable std::unique_ptr<control_collection> control_list;

        protected:
            ENGINE_INTERFACE_API container_control(const std::u32string &name, const std::u32string &type);
            ENGINE_INTERFACE_API virtual void validate_control(const control &item) const;
            ENGINE_INTERFACE_API virtual void notify_control_added(control &item, size_t index);
            ENGINE_INTERFACE_API virtual void notify_control_removed(control &item, size_t index);
            ENGINE_INTERFACE_API virtual void notify_control_list_cleared();
            ENGINE_INTERFACE_API virtual std::vector<control *> get_active_control_list() const;
            ENGINE_INTERFACE_API virtual bool is_control_active(const control &item) const;
            ENGINE_INTERFACE_API virtual std::optional<rectangle_t> get_managed_control_rectangle(const control &item, const rectangle_t &rectangle) const;
            ENGINE_INTERFACE_API virtual std::optional<int64_t> get_selection_index_at(double left, double top, const rectangle_t &rectangle) const;

        public:
            event_container<control_collection_event_args_t> on_control_added;
            event_container<control_collection_event_args_t> on_control_removed;

            ENGINE_INTERFACE_API virtual control_collection &get_control_list();
            ENGINE_INTERFACE_API virtual const control_collection &get_control_list() const;
            ENGINE_INTERFACE_API virtual std::vector<control *> get_active_item_list() const;
    };
}