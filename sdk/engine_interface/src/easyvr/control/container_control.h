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

namespace easyvr
{
    using std::optional;
    using std::u32string;
    using std::vector;

    class container_control : public control
    {
        private:
            friend class control_access;
            friend class ui_runtime;
            friend class scrollpanel;
            control_collection control_list;

        protected:
            ENGINE_INTERFACE_API container_control(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API virtual optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const;
            ENGINE_INTERFACE_API virtual optional<int64_t> get_selection_index_at(double left, double top, const rectangle_t &rectangle) const;

        public:
            event_container<event_data_t &> on_control_added;
            event_container<event_data_t &> on_control_removed;

            ENGINE_INTERFACE_API virtual control_collection &get_control_list();
            ENGINE_INTERFACE_API virtual const control_collection &get_control_list() const;
            ENGINE_INTERFACE_API virtual vector<control *> get_child_list() const;
            ENGINE_INTERFACE_API virtual vector<control *> get_active_child_list() const;
            ENGINE_INTERFACE_API virtual bool contains_child(const control &child) const;
            ENGINE_INTERFACE_API virtual bool contains_child(const u32string &child_name) const;
            ENGINE_INTERFACE_API virtual size_t get_child_count() const;
            ENGINE_INTERFACE_API virtual control &get_child(size_t index) const;
            ENGINE_INTERFACE_API virtual control &get_child(const u32string &child_name) const;
            ENGINE_INTERFACE_API virtual size_t get_child_index(const control &child) const;
            ENGINE_INTERFACE_API virtual void insert_child(size_t index, control &child, const u32string &text);
            ENGINE_INTERFACE_API virtual void insert_child(size_t index, std::shared_ptr<control> child, const u32string &text);
            ENGINE_INTERFACE_API virtual std::shared_ptr<control> remove_child(control &child);
            ENGINE_INTERFACE_API virtual void clear_child_list();
            ENGINE_INTERFACE_API virtual void set_child_text(control &child, const u32string &text);
            ENGINE_INTERFACE_API virtual const u32string &get_child_collection_name() const;
            ENGINE_INTERFACE_API virtual const u32string &get_child_reference_name() const;
            ENGINE_INTERFACE_API virtual optional<u32string> get_child_text(const control &child) const;
            ENGINE_INTERFACE_API virtual optional<u32string> get_selected_child_property_name() const;
            ENGINE_INTERFACE_API virtual optional<int64_t> get_collection_selected_index() const;
            ENGINE_INTERFACE_API virtual control *get_selected_child() const;
            ENGINE_INTERFACE_API virtual bool is_child_active(const control &child) const;
            ENGINE_INTERFACE_API virtual void add(control &child);
            ENGINE_INTERFACE_API virtual void add(std::shared_ptr<control> child);
            ENGINE_INTERFACE_API virtual void insert(size_t index, control &child);
            ENGINE_INTERFACE_API virtual void insert(size_t index, std::shared_ptr<control> child);
            ENGINE_INTERFACE_API virtual void remove(control &child);
            ENGINE_INTERFACE_API virtual void clear();
    };
}