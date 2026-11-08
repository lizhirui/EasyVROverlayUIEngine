#pragma once

#include <asio/awaitable.hpp>
#include <asio/ip/tcp.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>

using std::shared_ptr;
class tls_server;

class tls_connection
{
    private:
        class implementation;
        shared_ptr<implementation> state;

        tls_connection(shared_ptr<asio::ip::tcp::socket> socket, const tls_server &server);
        friend class tls_server;

    public:
        tls_connection(tls_connection &&other) noexcept;
        tls_connection(const tls_connection &) = delete;
        ~tls_connection();
        tls_connection &operator=(tls_connection &&other) noexcept;
        tls_connection &operator=(const tls_connection &) = delete;
        asio::awaitable<void> handshake();
        asio::awaitable<bool> read_exact(uint8_t *data, size_t size);
        asio::awaitable<bool> write_exact(const uint8_t *data, size_t size);
        void close() noexcept;
};