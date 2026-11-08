#pragma once

#include <memory>

using std::unique_ptr;

class tls_server_credential
{
    private:
        class implementation;
        unique_ptr<implementation> state;

    public:
        explicit tls_server_credential(const void *certificate);
        tls_server_credential(const tls_server_credential &) = delete;
        ~tls_server_credential();
        tls_server_credential &operator=(const tls_server_credential &) = delete;
        void *get_native_handle() const;
};