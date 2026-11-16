#pragma once

#include "engine_interface_api.h"
#include "common/value.h"
#include <chrono>
#include <functional>
#include <memory>
#include <optional>

namespace easyvrui
{
    class ui_runtime;
    class dialog_context;

    class dialog_future
    {
        private:
            class implementation;
            std::unique_ptr<implementation> state;
            friend class ui_runtime;
            friend class dialog_context;

            explicit dialog_future(std::function<void(std::optional<std::chrono::steady_clock::time_point>)> pump_owner);
            void finish(const json &value);

        public:
            dialog_future(const dialog_future &) = delete;
            ENGINE_INTERFACE_API ~dialog_future();
            dialog_future &operator=(const dialog_future &) = delete;
            ENGINE_INTERFACE_API bool is_done() const;
            ENGINE_INTERFACE_API bool wait_for(std::chrono::milliseconds timeout);
            ENGINE_INTERFACE_API json get_result();
    };
}