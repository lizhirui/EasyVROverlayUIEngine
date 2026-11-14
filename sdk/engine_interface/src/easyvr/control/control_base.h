#pragma once

#include "engine_interface_api.h"
#include "property.h"
#include "event/event_container.h"
#include "property_change_guard.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>

namespace easyvr
{
    using std::u32string;
    class ui_runtime;
    class control_base;
    class text_editor;

    struct event_data_t
    {
        control_base &source;
        property_container data;
        u32string name;
    };

    class control_base : public std::enable_shared_from_this<control_base>
    {
        private:
            friend class control_access;
            friend class text_editor;
            friend class menubar;
            friend class control_collection;
            friend class menuitem_collection;
            friend class tabpage_collection;
            friend class window;
            const u32string NAME;
            const u32string TYPE;
            ui_runtime *owner_runtime;
            std::thread::id owner_thread;
            std::weak_ptr<uint8_t> runtime_lifetime;
            uint64_t object_id = 0u;
            std::shared_ptr<uint8_t> dispatch_lifetime;
            std::weak_ptr<uint8_t> dispatch_token;
            std::function<void(std::function<void()>)> owner_dispatcher;
            control_base *parent = nullptr;
            bool disposed = false;
            size_t change_depth = 0u;
            property_container previous_property_container;
            friend class property_change_guard;
            friend class ui_runtime;

            ENGINE_INTERFACE_API void attach_parent(control_base &owner);
            ENGINE_INTERFACE_API void detach_parent();
            void begin_change();
            void finish_change();
            void require_owner_thread() const;
            control_base(const control_base &) = delete;
            control_base &operator=(const control_base &) = delete;

        protected:
            ENGINE_INTERFACE_API virtual void get_property_container(property_container &result) const;
            ENGINE_INTERFACE_API virtual void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr);
            ENGINE_INTERFACE_API control_base(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API virtual bool get_has_runtime() const noexcept;
            ENGINE_INTERFACE_API virtual ui_runtime &get_runtime() const;
            ENGINE_INTERFACE_API virtual void initialize_text_editor(text_editor &editor);
            ENGINE_INTERFACE_API virtual void process_property_change(event_data_t &event);
            ENGINE_INTERFACE_API virtual void process_change_completed(const property_container &previous, const property_container &current);
            ENGINE_INTERFACE_API virtual bool get_is_visual_property(const u32string &key) const;
            ENGINE_INTERFACE_API virtual text_editor *get_editor();
            ENGINE_INTERFACE_API virtual const text_editor *get_editor() const;
            ENGINE_INTERFACE_API virtual void process_input(event_data_t &event);

        public:
            event_container<event_data_t &> on_disposed;
            event_container<event_data_t &> on_property_changed;
            event_container<event_data_t &> on_controller_input;

            ENGINE_INTERFACE_API virtual ~control_base();
            ENGINE_INTERFACE_API virtual uint64_t get_id() const;
            ENGINE_INTERFACE_API virtual control_base *get_parent() const;
            ENGINE_INTERFACE_API virtual bool get_disposed() const;
            ENGINE_INTERFACE_API virtual void invalidate();
            ENGINE_INTERFACE_API virtual void dispose();
            ENGINE_INTERFACE_API virtual void begin_invoke(std::function<void()> callback);
            ENGINE_INTERFACE_API virtual property_change_guard get_change_guard();
            ENGINE_INTERFACE_API virtual const u32string &get_name() const;
            ENGINE_INTERFACE_API virtual const u32string &get_type() const;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&)
            {
            }
    };
}