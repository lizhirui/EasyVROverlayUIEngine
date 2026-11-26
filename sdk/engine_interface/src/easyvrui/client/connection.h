#pragma once

#include "engine_interface_api.h"
#include "easyvrui/serialization/wire_value.h"
#include "common/value.h"
#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>

namespace easyvrui
{
    class ui_runtime;

    class connection
    {
        private:
            friend class ui_runtime;
            class implementation;
            std::shared_ptr<implementation> state;

            void retire_connection();
            std::exception_ptr pump_message_list();
            void drain();

        public:
            std::function<void(const json &)> event_callback;

            ENGINE_INTERFACE_API connection();
            ENGINE_INTERFACE_API ~connection();
            connection(const connection &) = delete;
            connection &operator=(const connection &) = delete;
            static json get_response_value(const json &response);
            ENGINE_INTERFACE_API void open();
            ENGINE_INTERFACE_API void set_session_name(const std::u32string &session_name);
            ENGINE_INTERFACE_API const std::u32string &get_session_name() const;
            ENGINE_INTERFACE_API void close();
            ENGINE_INTERFACE_API bool get_connected() const;
            bool get_has_disconnected_session() const;
            uint64_t get_session_id() const;
            ENGINE_INTERFACE_API json request(json message, std::chrono::milliseconds timeout = std::chrono::seconds(15));
            ENGINE_INTERFACE_API uint64_t send(json message, std::function<void(const json &)> completion = {});
            ENGINE_INTERFACE_API void post(std::function<void()> callback);
            ENGINE_INTERFACE_API std::function<void(std::function<void()>)> get_dispatcher(bool preserve_on_close = false) const;
            ENGINE_INTERFACE_API void pump();
            ENGINE_INTERFACE_API void wait_until(std::optional<std::chrono::steady_clock::time_point> deadline = std::nullopt);
    };
}