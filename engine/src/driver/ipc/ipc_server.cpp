#include "ipc_server.h"
#include "ipc_transport.h"
#include "ipc_connection.h"
#include "ipc_protocol.h"
#include "common/error.h"
#include "tls_server.h"
#include <asio/executor_work_guard.hpp>
#include <asio/error.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/address_v4.hpp>
#include <asio/ip/address_v6.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/ip/v6_only.hpp>
#include <asio/post.hpp>
#include <asio/steady_timer.hpp>
#include <json.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <system_error>

using namespace std;

class ipc_server::implementation
{
    private:
        static constexpr uint64_t FIRST_SESSION_ID = 1u;
        static constexpr uint32_t ACCEPT_RETRY_DELAY_MILLISECOND = 250u;
        using work_guard_t = asio::executor_work_guard<asio::io_context::executor_type>;
        asio::io_context context;
        work_guard_t work;
        asio::ip::tcp::acceptor listener_v4;
        asio::ip::tcp::acceptor listener_v6;
        asio::steady_timer accept_retry_v4;
        asio::steady_timer accept_retry_v6;
        uint16_t service_port;
        shared_ptr<tls_server> transport;
        request_handler_t request_handler;
        disconnected_handler_t disconnected_handler;
        error_handler_t diagnostic_handler;
        error_handler_t failure_handler;
        mutex connection_mutex;
        unordered_map<uint64_t, shared_ptr<ipc_connection>> connection_map;
        jthread worker;
        atomic<bool> started = false;
        atomic<bool> closing{false};
        uint64_t next_session_id = FIRST_SESSION_ID;

        shared_ptr<ipc_connection> get_connection(uint64_t session_id)
        {
            lock_guard lock(connection_mutex);
            auto found = connection_map.find(session_id);
            return (found == connection_map.end()) ? nullptr : found->second;
        }

        void report(const error_handler_t &handler, exception_ptr error) noexcept
        {
            if(!handler)
            {
                return;
            }

            try
            {
                handler(move(error));
            }
            catch(...)
            {
            }
        }

        void shutdown() noexcept
        {
            if(closing.exchange(true))
            {
                return;
            }

            asio::error_code ignored;
            cancel_timer(accept_retry_v4);
            cancel_timer(accept_retry_v6);
            listener_v4.cancel(ignored);
            listener_v4.close(ignored);
            listener_v6.cancel(ignored);
            listener_v6.close(ignored);
            vector<shared_ptr<ipc_connection>> active_connection_list;
            {
                lock_guard lock(connection_mutex);
                active_connection_list.reserve(connection_map.size());

                for(const auto &entry : connection_map)
                {
                    active_connection_list.push_back(entry.second);
                }

                connection_map.clear();
            }

            for(const auto &connection : active_connection_list)
            {
                connection->close();
            }

            work.reset();
        }

        void fail(exception_ptr error) noexcept
        {
            report(failure_handler, move(error));
            shutdown();
        }

        void handle_connection_closed(uint64_t session_id, exception_ptr error) noexcept
        {
            bool removed = false;
            {
                lock_guard lock(connection_mutex);
                removed = connection_map.erase(session_id) > 0u;
            }

            if(error)
            {
                report(diagnostic_handler, move(error));
            }

            if(removed && !closing.load())
            {
                try
                {
                    disconnected_handler(session_id);
                }
                catch(...)
                {
                    fail(current_exception());
                }
            }
        }

        void handle_message_received(uint64_t session_id, process_identity_t process, const nlohmann::json &message) noexcept
        {
            auto connection = get_connection(session_id);

            if(!connection || !connection->is_connected())
            {
                return;
            }

            try
            {
                auto id = message.at(get_common_key(common_key_t::id));

                request_handler(session_id, process, message, [weak = weak_ptr<ipc_connection>(connection), id](const nlohmann::json &answer)
                {
                    if(auto current = weak.lock())
                    {
                        auto response = answer;
                        response[get_common_key(common_key_t::id)] = id;
                        response[get_common_key(common_key_t::message_type)] = get_message_type_key(message_type_key_t::response);
                        current->send(response);
                    }
                });
            }
            catch(...)
            {
                fail(current_exception());
            }
        }

        void handle_connection_accepted(asio::ip::tcp::socket socket)
        {
            uint64_t session_id = next_session_id;
            next_session_id++;

            auto connection = make_shared<ipc_connection>(move(socket), session_id, transport, transport->get_access_credential(), [this](uint64_t current_session_id, process_identity_t process, const nlohmann::json &message)
            {
                auto queued_message = message;

                asio::post(context, [this, current_session_id, process, queued_message = move(queued_message)]()
                {
                    handle_message_received(current_session_id, process, queued_message);
                });
            },

            [this](uint64_t current_session_id, exception_ptr current_error)
            {
                asio::post(context, [this, current_session_id, current_error = move(current_error)]() mutable
                {
                    handle_connection_closed(current_session_id, move(current_error));
                });
            });
            {
                lock_guard lock(connection_mutex);
                connection_map.emplace(session_id, connection);
            }

            try
            {
                connection->start();
            }
            catch(...)
            {
                lock_guard lock(connection_mutex);
                connection_map.erase(session_id);
                throw;
            }
        }

        bool is_accept_error_fatal(const asio::ip::tcp::acceptor &listener, const asio::error_code &error) const
        {
            return (!listener.is_open() || (error == asio::error::bad_descriptor)) || ((error == asio::error::not_socket) || (error == asio::error::operation_not_supported));
        }

        void retry_accept(asio::ip::tcp::acceptor &listener)
        {
            auto &timer = (&listener == &listener_v4) ? accept_retry_v4 : accept_retry_v6;
            timer.expires_after(chrono::milliseconds(ACCEPT_RETRY_DELAY_MILLISECOND));

            timer.async_wait([this, &listener](const asio::error_code &error)
            {
                if(error || closing.load())
                {
                    return;
                }

                accept_next(listener);
            });
        }

        void handle_accept_completed(asio::ip::tcp::acceptor &listener, const asio::error_code &error, asio::ip::tcp::socket socket) noexcept
        {
            if(closing.load())
            {
                return;
            }

            if(error)
            {
                if(closing.load())
                {
                    return;
                }

                exception_ptr failure = make_exception_ptr(engine_error(error_key_t::service_accept_failed, vector<string>{to_string(error.value()), error.message()}));

                if(is_accept_error_fatal(listener, error))
                {
                    fail(move(failure));
                    return;
                }

                report(diagnostic_handler, move(failure));
                retry_accept(listener);
                return;
            }

            try
            {
                handle_connection_accepted(move(socket));
            }
            catch(...)
            {
                report(diagnostic_handler, current_exception());
            }

            if(!closing.load())
            {
                accept_next(listener);
            }
        }

        void accept_next(asio::ip::tcp::acceptor &listener)
        {
            listener.async_accept([this, &listener](const asio::error_code &error, asio::ip::tcp::socket socket)
            {
                handle_accept_completed(listener, error, move(socket));
            });
        }

    public:
        implementation(uint16_t port, const string &access_credential) : work(asio::make_work_guard(context)), listener_v4(context), listener_v6(context), accept_retry_v4(context), accept_retry_v6(context), service_port(port), transport(make_shared<tls_server>(access_credential))
        {
            asio::error_code error;
            listener_v4.open(asio::ip::tcp::v4(), error);
            REQUIRE(!error, error_key_t::server_socket_failed);
            listener_v4.bind(asio::ip::tcp::endpoint(asio::ip::address_v4::any(), service_port), error);
            REQUIRE(!error, error_key_t::service_listen_failed);
            listener_v4.listen(asio::socket_base::max_listen_connections, error);
            REQUIRE(!error, error_key_t::service_listen_failed);
            listener_v6.open(asio::ip::tcp::v6(), error);
            REQUIRE(!error, error_key_t::server_socket_failed);
            listener_v6.set_option(asio::ip::v6_only(true), error);
            REQUIRE(!error, error_key_t::listener_configuration_failed);
            listener_v6.bind(asio::ip::tcp::endpoint(asio::ip::address_v6::any(), service_port), error);
            REQUIRE(!error, error_key_t::service_listen_failed);
            listener_v6.listen(asio::socket_base::max_listen_connections, error);
            REQUIRE(!error, error_key_t::service_listen_failed);
        }

        ~implementation() = default;

        void start(const request_handler_t &request, const disconnected_handler_t &disconnected, const error_handler_t &diagnostic, const error_handler_t &failure)
        {
            REQUIRE(!started.exchange(true), error_key_t::service_already_started);
            REQUIRE(!closing.load(), error_key_t::service_stopped);
            request_handler = request;
            disconnected_handler = disconnected;
            diagnostic_handler = diagnostic;
            failure_handler = failure;
            accept_next(listener_v4);
            accept_next(listener_v6);

            worker = jthread([this]()
            {
                for(;;)
                {
                    try
                    {
                        context.run();
                        break;
                    }
                    catch(...)
                    {
                        fail(current_exception());
                    }
                }
            });
        }

        void close() noexcept
        {
            if(worker.joinable())
            {
                asio::post(context, [this]()
                {
                    shutdown();
                });

                try
                {
                    worker.join();
                }
                catch(...)
                {
                    report(diagnostic_handler, current_exception());
                }
            }
            else
            {
                shutdown();
            }
        }

        uint16_t get_port() const
        {
            return service_port;
        }

        const string &get_access_credential() const
        {
            return transport->get_access_credential();
        }

        const string &get_public_key_fingerprint() const
        {
            return transport->get_public_key_fingerprint();
        }

        bool send(uint64_t session_id, const nlohmann::json &message)
        {
            auto connection = get_connection(session_id);
            return connection && connection->send(message);
        }

        bool disconnect(uint64_t session_id)
        {
            auto connection = get_connection(session_id);

            if(!connection)
            {
                return false;
            }

            connection->close();
            return true;
        }
};

ipc_server::ipc_server(uint16_t port, const string &access_credential) : state(make_unique<implementation>(port, access_credential))
{
}

void ipc_server::start(const request_handler_t &request, const disconnected_handler_t &disconnected, const error_handler_t &diagnostic, const error_handler_t &failure)
{
    state->start(request, disconnected, diagnostic, failure);
}

void ipc_server::close() noexcept
{
    state->close();
}

ipc_server::~ipc_server()
{
    close();
}

uint16_t ipc_server::get_port() const
{
    return state->get_port();
}

const string &ipc_server::get_access_credential() const
{
    return state->get_access_credential();
}

const string &ipc_server::get_public_key_fingerprint() const
{
    return state->get_public_key_fingerprint();
}

bool ipc_server::send(uint64_t session_id, const nlohmann::json &message)
{
    return state->send(session_id, message);
}

bool ipc_server::disconnect(uint64_t session_id)
{
    return state->disconnect(session_id);
}