#pragma once

#include <asio/ip/tcp.hpp>
#include "driver/process/process_watch.h"
#include <json.hpp>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>

using std::exception_ptr;
using std::function;
using std::shared_ptr;
using std::string;
class tls_server;

class ipc_connection
{
    private:
        class implementation;
        shared_ptr<implementation> state;

    public:
        using message_handler_t = function<void(uint64_t, process_identity_t, const nlohmann::json &)>;
        using closed_handler_t = function<void(uint64_t, exception_ptr)>;

        ipc_connection(asio::ip::tcp::socket socket, uint64_t session_id, shared_ptr<tls_server> transport, const string &access_credential, message_handler_t message_handler, closed_handler_t closed_handler);
        ipc_connection(const ipc_connection &) = delete;
        ipc_connection &operator=(const ipc_connection &) = delete;
        void start();
        void close() noexcept;
        ~ipc_connection();
        bool is_connected() const noexcept;
        string get_session_name() const;
        bool send(const nlohmann::json &message);
};