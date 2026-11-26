#pragma once

#include "engine_interface_api.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace easyvrui
{
    using std::u32string;
    class ui_runtime;
    class control_base;
    class text_editor;

    class control_base : public std::enable_shared_from_this<control_base>
    {
        private:
            friend class control_access;
            friend class text_editor;
            friend class menubar;
            friend class control_collection;
            friend class tabpage_collection;
            friend class window;
            const u32string NAME;
            const u32string TYPE;
            u32string tag;
            ui_runtime *owner_runtime;
            std::thread::id owner_thread;
            std::weak_ptr<uint8_t> runtime_lifetime;
            uint64_t object_id = 0u;
            std::shared_ptr<uint8_t> dispatch_lifetime;
            std::weak_ptr<uint8_t> dispatch_token;
            std::function<void(std::function<void()>)> owner_dispatcher;
            control_base *parent = nullptr;
            bool disposed = false;
            bool disposing = false;
            friend class ui_runtime;

            ENGINE_INTERFACE_API void attach_parent(control_base &owner);
            ENGINE_INTERFACE_API void detach_parent();
            void require_owner_thread() const;
            control_base(const control_base &) = delete;
            control_base &operator=(const control_base &) = delete;

        protected:
            event_container<controller_event_args_t> on_controller_input;

            ENGINE_INTERFACE_API virtual std::shared_ptr<control_base> get_retained_owner();
            ENGINE_INTERFACE_API virtual bool notify_property_changed(std::u32string_view name, bool changed, event_container<event_args_t> *specific = nullptr, bool redraw = true);

            template <typename value_type>
            bool notify_property_changed(std::u32string_view name, const value_type &old, const value_type &next, event_container<event_args_t> *specific = nullptr, bool redraw = true)
            {
                return notify_property_changed(name, old != next, specific, redraw);
            }

            ENGINE_INTERFACE_API control_base(const u32string &name, const u32string &type);
            ENGINE_INTERFACE_API virtual bool get_has_runtime() const noexcept;
            ENGINE_INTERFACE_API virtual ui_runtime &get_runtime() const;
            ENGINE_INTERFACE_API virtual void initialize_text_editor(text_editor &editor);
            ENGINE_INTERFACE_API virtual text_editor *get_editor();
            ENGINE_INTERFACE_API virtual const text_editor *get_editor() const;
            ENGINE_INTERFACE_API virtual void process_input(control_input_event_args_t &event);

        public:
            event_container<event_args_t> on_disposed;
            event_container<property_changed_event_args_t> on_property_changed;
            event_container<event_args_t> on_tag_changed;

            ENGINE_INTERFACE_API virtual ~control_base();
            ENGINE_INTERFACE_API virtual uint64_t get_id() const;
            ENGINE_INTERFACE_API virtual control_base *get_parent() const;
            ENGINE_INTERFACE_API virtual bool get_disposed() const;
            ENGINE_INTERFACE_API virtual void invalidate();
            ENGINE_INTERFACE_API virtual void dispose();
            ENGINE_INTERFACE_API virtual void begin_invoke(std::function<void()> callback);
            ENGINE_INTERFACE_API virtual const u32string &get_name() const;
            ENGINE_INTERFACE_API virtual const u32string &get_type() const;
            ENGINE_INTERFACE_API virtual const u32string &get_tag() const;
            ENGINE_INTERFACE_API virtual void set_tag(const u32string &value);
    };
}