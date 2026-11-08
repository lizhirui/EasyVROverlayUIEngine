#pragma once

class stop_signal
{
    private:
        class implementation;

        stop_signal();
        ~stop_signal();

    public:
        stop_signal(const stop_signal &) = delete;
        stop_signal &operator=(const stop_signal &) = delete;
        static stop_signal &get_instance();
        void request();
        bool is_requested() const;
};