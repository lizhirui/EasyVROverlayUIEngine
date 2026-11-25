#pragma once

#include <memory>
#include <cstdint>

class stop_signal
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

        stop_signal();
        ~stop_signal();

    public:
        stop_signal(const stop_signal &) = delete;
        stop_signal &operator=(const stop_signal &) = delete;
        static stop_signal &get_instance();
        void watch_service(const wchar_t *stop_name, const wchar_t *lifetime_name);
        void request();
        bool is_requested() const;
        bool wait_for_event(void *event, void *process, void *cancel, uint32_t timeout) const;
};