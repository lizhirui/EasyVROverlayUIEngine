#pragma once

#include <asio/io_context.hpp>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

using std::function;
using std::shared_ptr;
using std::vector;

class bootstrap_connection
{
    private:
        class implementation;
        shared_ptr<implementation> state;

    public:
        using connected_handler_t = function<void()>;
        using closed_handler_t = function<void()>;

        bootstrap_connection(asio::io_context &context, uintptr_t pipe, shared_ptr<const vector<uint8_t>> frame);
        bootstrap_connection(const bootstrap_connection &) = delete;
        void close() noexcept;
        ~bootstrap_connection();
        bootstrap_connection &operator=(const bootstrap_connection &) = delete;
        void start(connected_handler_t connected, closed_handler_t closed);
};