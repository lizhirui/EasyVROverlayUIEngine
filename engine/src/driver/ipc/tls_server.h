#pragma once

#include <asio/ip/tcp.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

using std::shared_ptr;
using std::string;
using std::unique_ptr;
class tls_connection;
class tls_server_credential;

class tls_server
{
    private:
        class implementation;
        unique_ptr<implementation> state;

        shared_ptr<tls_server_credential> get_tls_credential() const;
        friend class tls_connection;

    public:
        explicit tls_server(const string &access_credential);
        tls_server(const tls_server &) = delete;
        ~tls_server();
        tls_server &operator=(const tls_server &) = delete;
        unique_ptr<tls_connection> accept(shared_ptr<asio::ip::tcp::socket> socket) const;
        const string &get_access_credential() const;
        const string &get_public_key_fingerprint() const;
};