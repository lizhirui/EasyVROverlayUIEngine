#pragma once

#include "common/screenshot_target.h"
#include <functional>
#include <memory>

using std::unique_ptr;
class service_runtime;

class keyboard_broker
{
    private:
        class implementation;
        unique_ptr<implementation> state;

    public:
        std::function<void()> on_desktop_requested;
        std::function<void()> on_language_requested;
        std::function<void(bool)> on_physical_mode_changed;
        std::function<void(screenshot_target_t)> on_screenshot_requested;

        keyboard_broker();
        keyboard_broker(const keyboard_broker &) = delete;
        ~keyboard_broker();
        keyboard_broker &operator=(const keyboard_broker &) = delete;
        void update(service_runtime &runtime);
};