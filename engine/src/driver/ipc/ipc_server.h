#pragma once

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

class ipc_server
{
    private:
        class implementation;
        shared_ptr<implementation> state;

    public:
        using reply = function<void(const nlohmann::json &)>;
        using request_handler_t = function<void(uint64_t, process_identity_t, const nlohmann::json &, reply)>;
        using disconnected_handler_t = function<void(uint64_t)>;
        using error_handler_t = function<void(exception_ptr)>;

        ipc_server(uint16_t port, const string &access_credential);
        ipc_server(const ipc_server &) = delete;
        ipc_server &operator=(const ipc_server &) = delete;
        void start(const request_handler_t &request, const disconnected_handler_t &disconnected, const error_handler_t &diagnostic, const error_handler_t &failure);
        void close() noexcept;
        ~ipc_server();
        uint16_t get_port() const;
        const string &get_access_credential() const;
        const string &get_public_key_fingerprint() const;
        string get_session_name(uint64_t session_id) const;
        bool send(uint64_t session_id, const nlohmann::json &message);
        void broadcast_event(const nlohmann::json &message);
        bool disconnect(uint64_t session_id);
};