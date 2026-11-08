#pragma once

#include "engine_interface_api.h"
#include "common/value.h"
#include <chrono>
#include <functional>
#include <optional>
#include <thread>

namespace easyvr
{
    class ui_runtime;

    class dialog_future
    {
        private:
            std::function<void(std::optional<std::chrono::steady_clock::time_point>)> pump_owner;
            std::thread::id owner_thread;
            bool complete = false;
            json result;
            friend class ui_runtime;

            void require_owner_thread() const;
            explicit dialog_future(std::function<void(std::optional<std::chrono::steady_clock::time_point>)> pump_owner);

        public:
            ENGINE_INTERFACE_API bool is_done() const;
            ENGINE_INTERFACE_API bool wait_for(std::chrono::milliseconds timeout);
            ENGINE_INTERFACE_API json get_result();
            ENGINE_INTERFACE_API void finish(const json &value);
    };
}