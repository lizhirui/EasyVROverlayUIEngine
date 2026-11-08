#pragma once

#include <memory>

using std::unique_ptr;
class service_runtime;

class keyboard_broker
{
    private:
        class implementation;
        unique_ptr<implementation> state;

    public:
        keyboard_broker();
        keyboard_broker(const keyboard_broker &) = delete;
        ~keyboard_broker();
        keyboard_broker &operator=(const keyboard_broker &) = delete;
        void update(service_runtime &runtime);
};