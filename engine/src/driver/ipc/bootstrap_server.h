#pragma once

#include <cstdint>
#include <memory>
#include <string>

using std::string;
using std::unique_ptr;

class bootstrap_server
{
    private:
        class implementation;
        unique_ptr<implementation> state;

    public:
        bootstrap_server();
        bootstrap_server(const bootstrap_server &) = delete;
        void close() noexcept;
        ~bootstrap_server();
        bootstrap_server &operator=(const bootstrap_server &) = delete;
        bool is_owner() const;
        void publish(uint16_t port, const string &access_credential, const string &public_key_fingerprint);
};