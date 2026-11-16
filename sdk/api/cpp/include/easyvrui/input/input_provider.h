#pragma once

#include "engine_interface_api.h"
#include "control/property.h"
#include "event/event_signal.h"
#include "render/render_context.h"
#include <cstdint>
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <optional>

namespace easyvrui
{
    enum class event_type_key_t;

    enum class input_role_t
    {
        layout,
        ime
    };

    enum class input_provider_state_t
    {
        stopped,
        starting,
        running
    };

    struct provider_info_t
    {
        uint64_t id = 0u;
        std::u32string name;
        std::u32string language = U"en";
        input_role_t role = input_role_t::ime;
        input_provider_state_t state = input_provider_state_t::stopped;
        bool configured = false;
        bool active = false;
        bool default_provider = false;
        uint32_t process_id = 0u;
        std::string error;

        bool operator==(const provider_info_t &other) const = default;
    };

    struct input_ui_state_t
    {
        bool active = false;
        bool physical = false;
        std::optional<render_rectangle_t> rectangle;
    };

    enum class input_event_type_t
    {
        unknown,
        key_down,
        key_up,
        ime_submit
    };

    struct input_event_t
    {
        std::string event_type;
        std::u32string key;
        std::u32string text;
        bool shift = false;
        bool ctrl = false;
        bool alt = false;
        bool meta = false;
        bool handled = false;
        property_container data;

        ENGINE_INTERFACE_API input_event_type_t get_type() const;
    };

    class input_provider
    {
        private:
            friend class ui_runtime;
            friend class binding_support;
            bool registered = false;
            bool registering = false;
            bool draining = false;
            bool drain_ack_pending = false;
            bool drain_ack_sent = false;
            size_t input_task_count = 0u;
            size_t pending_send_count = 0u;
            input_role_t role = input_role_t::ime;
            input_ui_state_t state;
            std::vector<provider_info_t> provider_list;
            std::shared_ptr<uint8_t> lifetime = std::make_shared<uint8_t>(uint8_t{});

            static input_provider *&get_current_provider();
            static json get_wire_event(const input_event_t &event, json wire_event);
            static bool dispatch_event(const json &message, event_type_key_t type);
            void finish_drain();
            void send_event(json event);
            static bool dispatch_message(const json &message);

        protected:
            ENGINE_INTERFACE_API virtual void process_state(input_ui_state_t &state);
            ENGINE_INTERFACE_API virtual void process_input(input_event_t &event);
            ENGINE_INTERFACE_API virtual void process_drain();

        public:
            event_signal<input_provider, input_ui_state_t> on_state_changed;
            event_signal<input_provider, input_event_t> on_input;

            ENGINE_INTERFACE_API input_provider();
            ENGINE_INTERFACE_API virtual ~input_provider();
            input_provider(const input_provider &) = delete;
            input_provider &operator=(const input_provider &) = delete;
            ENGINE_INTERFACE_API const input_ui_state_t &get_state() const;
            ENGINE_INTERFACE_API input_role_t get_role() const;
            ENGINE_INTERFACE_API bool get_draining() const;
            ENGINE_INTERFACE_API const std::vector<provider_info_t> &get_provider_list() const;
            ENGINE_INTERFACE_API void register_provider(input_role_t role = input_role_t::ime, bool default_provider = false, const std::u32string &name = U"", const std::u32string &language = U"en");
            ENGINE_INTERFACE_API void begin_input_task();
            ENGINE_INTERFACE_API void finish_input_task();
            ENGINE_INTERFACE_API void send_event(const input_event_t &event);
            ENGINE_INTERFACE_API void commit_text(const std::u32string &text);
            ENGINE_INTERFACE_API void run();
    };
}