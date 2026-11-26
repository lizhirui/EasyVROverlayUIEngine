#include "ipc_connection.h"
#include "ipc_event_queue.h"
#include "common/protocol_key.h"
#include "ipc_transport.h"
#include "ipc_protocol.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "driver/process/application_environment.h"
#include "ipc_security.h"
#include "driver/process/process_watch.h"
#include "tls_connection.h"
#include "tls_server.h"
#include "serialization/frame_encode.h"
#include "serialization/json_encode.h"
#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/co_spawn.hpp>
#include <asio/dispatch.hpp>
#include <asio/error.hpp>
#include <asio/ip/address.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/post.hpp>
#include <asio/redirect_error.hpp>
#include <asio/steady_timer.hpp>
#include <asio/strand.hpp>
#include <asio/use_awaitable.hpp>
#include <json.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <list>
#include <exception>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <unordered_set>
#include <vector>
#include <string_view>
#include <system_error>

using namespace std;

class ipc_connection::implementation : public enable_shared_from_this<implementation>
{
    private:
        static constexpr size_t FRAME_READ_CHUNK_BYTE_COUNT = 16384u;
        static constexpr size_t OUTGOING_MESSAGE_LIMIT = 512u;
        asio::strand<asio::any_io_executor> executor;
        shared_ptr<asio::ip::tcp::socket> socket;
        shared_ptr<tls_server> transport;
        unique_ptr<tls_connection> secure;
        asio::steady_timer stage_deadline;
        asio::steady_timer write_deadline;
        asio::steady_timer heartbeat_timer;
        uint64_t stage_generation = 0u;
        uint64_t write_generation = 0u;
        uint64_t session_id;
        string access_credential;
        string session_token;
        string session_name;
        unique_ptr<process_watch> process;
        message_handler_t message_handler;
        closed_handler_t closed_handler;
        ipc_event_queue outgoing;
        unordered_set<uint64_t> pending_request_id_set;
        chrono::steady_clock::time_point last_received = chrono::steady_clock::now();
        exception_ptr terminal_error;
        size_t pending_task_count = 0u;
        atomic<bool> live = true;
        atomic<bool> verified = false;
        mutex lifecycle_mutex;
        bool started = false;
        bool stopping = false;
        bool writing = false;
        bool notified = false;

        static string build_authentication_message(const string &client_nonce, const string &server_nonce)
        {
            string result = IPC_AUTHENTICATION_CONTEXT;
            result += '\n';
            result += client_nonce;
            result += '\n';
            result += server_nonce;
            return result;
        }

        void remember_error(exception_ptr error) noexcept
        {
            if(!error || terminal_error)
            {
                return;
            }

            try
            {
                rethrow_exception(error);
            }
            catch(const engine_error &failure)
            {
                if(failure.get_key() == error_key_t::service_stopped)
                {
                    return;
                }
            }
            catch(...)
            {
            }

            terminal_error = move(error);
        }

        void notify_closed() noexcept
        {
            if((!stopping || (pending_task_count != 0u)) || notified)
            {
                return;
            }

            notified = true;

            try
            {
                closed_handler(session_id, terminal_error);
            }
            catch(...)
            {
            }
        }

        static void cancel_deadline(asio::steady_timer &timer, uint64_t &generation) noexcept
        {
            generation++;
            cancel_timer(timer);
        }

        void stop_transport(exception_ptr error = {}) noexcept
        {
            if(stopping)
            {
                return;
            }

            remember_error(move(error));
            stopping = true;
            live = false;
            verified = false;
            cancel_deadline(stage_deadline, stage_generation);
            cancel_deadline(write_deadline, write_generation);
            asio::error_code ignored;
            cancel_timer(heartbeat_timer);

            if(secure)
            {
                secure->close();
            }
            else
            {
                socket->cancel(ignored);
                socket->shutdown(asio::ip::tcp::socket::shutdown_both, ignored);
                socket->close(ignored);
            }

            outgoing.clear_queue();
            pending_request_id_set.clear();
            notify_closed();
        }

        bool stop_if_requested() noexcept
        {
            if(live.load())
            {
                return false;
            }

            stop_transport();
            return true;
        }

        void handle_task_completed(exception_ptr error) noexcept
        {
            if(!stopping && (error || !live.load()))
            {
                stop_transport(move(error));
            }

            pending_task_count--;
            notify_closed();
        }

        void launch(asio::awaitable<void> operation)
        {
            auto self = shared_from_this();
            pending_task_count++;

            try
            {
                asio::co_spawn(executor, move(operation), [self](exception_ptr error)
                {
                    self->handle_task_completed(move(error));
                });
            }
            catch(...)
            {
                pending_task_count--;
                throw;
            }
        }

        void start_deadline(asio::steady_timer &timer, uint64_t &generation, uint32_t milliseconds, error_key_t key)
        {
            generation++;
            uint64_t current_generation = generation;
            timer.expires_after(chrono::milliseconds(milliseconds));

            timer.async_wait([self = shared_from_this(), &generation, current_generation, key](const asio::error_code &error)
            {
                if((error || self->stopping) || (generation != current_generation))
                {
                    return;
                }

                if(self->stop_if_requested())
                {
                    return;
                }

                try
                {
                    self->stop_transport(make_exception_ptr(engine_error(key)));
                }
                catch(...)
                {
                    self->stop_transport(current_exception());
                }
            });
        }

        asio::awaitable<nlohmann::json> read_message()
        {
            frame_header_t header{};

            if(!(co_await secure->read_exact(header.data(), header.size())))
            {
                fail(error_key_t::service_stopped);
            }

            uint64_t length = decode_frame_size(header);
            REQUIRE((length > 0u) && (length <= static_cast<uint64_t>(numeric_limits<size_t>::max())), error_key_t::invalid_frame_length);
            vector<uint8_t> input;
            size_t byte_count = static_cast<size_t>(length);
            REQUIRE(byte_count <= input.max_size(), error_key_t::invalid_frame_length);

            while(input.size() < byte_count)
            {
                size_t offset = input.size();
                size_t count = min(byte_count - offset, FRAME_READ_CHUNK_BYTE_COUNT);
                input.resize(offset + count);

                if(!(co_await secure->read_exact(input.data() + offset, count)))
                {
                    fail(error_key_t::service_stopped);
                }

                if(input.size() < byte_count)
                {
                    co_await asio::post(executor, asio::use_awaitable);
                    REQUIRE(live.load() && !stopping, error_key_t::service_stopped);
                }
            }

            auto result = decode_json(string_view(reinterpret_cast<const char *>(input.data()), input.size()));
            REQUIRE(result.is_object(), error_key_t::json_object_required);
            last_received = chrono::steady_clock::now();
            co_return result;
        }

        asio::awaitable<void> write_message(nlohmann::json message, bool include_session)
        {
            REQUIRE(live.load() && !stopping, error_key_t::service_stopped);

            if(include_session)
            {
                message[get_common_key(common_key_t::session_id)] = session_id;
                message[get_common_key(common_key_t::session_token)] = session_token;
            }

            string text = encode_json(message);
            REQUIRE(!text.empty(), error_key_t::invalid_outgoing_frame_size);
            auto header = encode_frame_size(static_cast<uint64_t>(text.size()));
            REQUIRE(text.size() <= (numeric_limits<size_t>::max() - header.size()), error_key_t::invalid_outgoing_frame_size);
            vector<uint8_t> frame(header.begin(), header.end());
            frame.insert(frame.end(), text.begin(), text.end());
            start_deadline(write_deadline, write_generation, IPC_HEARTBEAT_TIMEOUT_MILLISECOND, error_key_t::tls_operation_failed);

            if(!(co_await secure->write_exact(frame.data(), frame.size())))
            {
                fail(error_key_t::service_stopped);
            }

            cancel_deadline(write_deadline, write_generation);
        }

        asio::awaitable<void> write_loop()
        {
            while(!stopping && !outgoing.is_empty())
            {
                auto message = outgoing.take_front_message();
                auto type = parse_message_type_key(message.value(get_common_key(common_key_t::message_type), string{}));
                bool response = type == message_type_key_t::response;
                uint64_t request_id = response ? read_json_unsigned(message.at(get_common_key(common_key_t::id))) : 0u;
                co_await write_message(move(message), true);

                if(response)
                {
                    pending_request_id_set.erase(request_id);
                }
            }

            writing = false;
        }

        void enqueue(nlohmann::json message)
        {
            if(!live.load() || stopping)
            {
                return;
            }

            outgoing.enqueue_message(move(message));
            REQUIRE(outgoing.get_message_count() <= OUTGOING_MESSAGE_LIMIT, error_key_t::heartbeat_timeout);

            if(!writing)
            {
                writing = true;
                launch(write_loop());
            }
        }

        asio::awaitable<void> authenticate()
        {
            nlohmann::json hello = co_await read_message();
            auto hello_type = parse_message_type_key(hello.value(get_common_key(common_key_t::message_type), string{}));
            REQUIRE(hello_type == message_type_key_t::client_hello, error_key_t::authentication_failed);
            REQUIRE(read_json_unsigned(hello.at(get_common_key(common_key_t::version))) == static_cast<uint64_t>(IPC_PROTOCOL_VERSION), error_key_t::authentication_failed);
            REQUIRE(hello.contains(get_request_key(request_key_t::client_nonce)) && hello[get_request_key(request_key_t::client_nonce)].is_string(), error_key_t::authentication_failed);
            REQUIRE(hello.contains(get_common_key(common_key_t::process_id)) && hello[get_common_key(common_key_t::process_id)].is_number_unsigned(), error_key_t::authentication_failed);
            REQUIRE(hello.contains(get_common_key(common_key_t::name)) && hello.at(get_common_key(common_key_t::name)).is_string(), error_key_t::authentication_failed);
            string name = hello.at(get_common_key(common_key_t::name)).get<string>();
            REQUIRE(!name.empty() && (name.find('\0') == string::npos), error_key_t::authentication_failed);
            convert_str_to_u32str(name);
            string client_nonce = hello.at(get_request_key(request_key_t::client_nonce)).get<string>();
            uint32_t claimed_process_id = static_cast<uint32_t>(read_json_unsigned(hello.at(get_common_key(common_key_t::process_id)), numeric_limits<uint32_t>::max()));

            if(process && (process->get_pid() != claimed_process_id))
            {
                fail(error_key_t::client_process_verification_failed);
            }

            string server_nonce = generate_random_hex(IPC_NONCE_BYTE_COUNT);
            nlohmann::json challenge{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::challenge)}, {get_common_key(common_key_t::version), IPC_PROTOCOL_VERSION}, {get_common_key(common_key_t::server_nonce), server_nonce}};
            co_await write_message(move(challenge), false);
            nlohmann::json authentication = co_await read_message();
            auto authentication_type = parse_message_type_key(authentication.value(get_common_key(common_key_t::message_type), string{}));
            REQUIRE(authentication_type == message_type_key_t::authenticate, error_key_t::authentication_failed);
            REQUIRE(authentication.contains(get_request_key(request_key_t::proof)) && authentication[get_request_key(request_key_t::proof)].is_string(), error_key_t::authentication_failed);
            string expected = calculate_hmac_sha256_hex(access_credential, build_authentication_message(client_nonce, server_nonce));
            string received = authentication.at(get_request_key(request_key_t::proof)).get<string>();
            REQUIRE(expected == received, error_key_t::authentication_failed);
            {
                lock_guard lock(lifecycle_mutex);
                session_name = move(name);
            }

            REQUIRE(!process || process->is_alive(), error_key_t::client_process_verification_failed);
            session_token = generate_random_hex(IPC_SESSION_TOKEN_BYTE_COUNT);
            uint32_t owner_process_id = process ? process->get_pid() : claimed_process_id;
            uint64_t owner_creation = process ? process->get_creation_time() : 0u;
            nlohmann::json welcome{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::welcome)}, {get_common_key(common_key_t::version), IPC_PROTOCOL_VERSION}, {get_common_key(common_key_t::session_id), session_id}, {get_common_key(common_key_t::session_token), session_token}, {get_common_key(common_key_t::process_id), get_current_process_id()}, {get_common_key(common_key_t::owner_process_id), owner_process_id}, {get_common_key(common_key_t::owner_created), owner_creation}};
            co_await write_message(move(welcome), false);
        }

        void handle_message(nlohmann::json message)
        {
            REQUIRE(read_json_unsigned(message.at(get_common_key(common_key_t::session_id))) == session_id, error_key_t::invalid_session);
            REQUIRE(message.value(get_common_key(common_key_t::session_token), string{}) == session_token, error_key_t::invalid_session);
            auto type = parse_message_type_key(message.value(get_common_key(common_key_t::message_type), string{}));

            if(type == message_type_key_t::heartbeat)
            {
                return;
            }

            REQUIRE(type == message_type_key_t::request, error_key_t::unknown_protocol_operation);
            REQUIRE(message.contains(get_common_key(common_key_t::id)) && message[get_common_key(common_key_t::id)].is_number_unsigned(), error_key_t::request_id_unsigned_required);
            REQUIRE(message.at(get_request_key(request_key_t::op)).is_string(), error_key_t::unknown_protocol_operation);
            uint64_t request_id = read_json_unsigned(message.at(get_common_key(common_key_t::id)));
            REQUIRE(pending_request_id_set.insert(request_id).second, error_key_t::request_id_unsigned_required);
            process_identity_t owner = process ? process_identity_t{process->get_pid(), process->get_creation_time()} : process_identity_t{};
            message_handler(session_id, owner, message);
        }

        asio::awaitable<void> run_heartbeat_loop()
        {
            while(!stopping)
            {
                heartbeat_timer.expires_after(chrono::milliseconds(IPC_HEARTBEAT_INTERVAL_MILLISECOND));
                asio::error_code error;
                co_await heartbeat_timer.async_wait(asio::redirect_error(asio::use_awaitable, error));

                if(stop_if_requested())
                {
                    co_return;
                }

                REQUIRE(!error, error_key_t::timer_wait_failed, to_string(error.value()));
                auto elapsed = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - last_received);
                REQUIRE(elapsed <= chrono::milliseconds(IPC_HEARTBEAT_TIMEOUT_MILLISECOND), error_key_t::heartbeat_timeout);

                if(process && !process->is_alive())
                {
                    stop_transport();
                    co_return;
                }

                if(!writing)
                {
                    enqueue(nlohmann::json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::heartbeat)}});
                }
            }
        }

        asio::awaitable<void> run()
        {
            secure = transport->accept(socket);
            start_deadline(stage_deadline, stage_generation, IPC_AUTHENTICATION_TIMEOUT_MILLISECOND, error_key_t::tls_operation_failed);
            co_await secure->handshake();
            start_deadline(stage_deadline, stage_generation, IPC_AUTHENTICATION_TIMEOUT_MILLISECOND, error_key_t::authentication_failed);
            co_await authenticate();
            cancel_deadline(stage_deadline, stage_generation);

            if(stop_if_requested())
            {
                co_return;
            }

            verified = true;
            launch(run_heartbeat_loop());

            while(!stop_if_requested())
            {
                auto message = co_await read_message();

                if(stop_if_requested())
                {
                    co_return;
                }

                handle_message(move(message));
            }
        }

    public:
        implementation(asio::ip::tcp::socket accepted_socket, uint64_t session_id, shared_ptr<tls_server> transport, const string &access_credential, message_handler_t message_handler, closed_handler_t closed_handler) : executor(asio::make_strand(accepted_socket.get_executor())), socket(make_shared<asio::ip::tcp::socket>(move(accepted_socket))), transport(move(transport)), stage_deadline(executor), write_deadline(executor), heartbeat_timer(executor), session_id(session_id), access_credential(access_credential), message_handler(move(message_handler)), closed_handler(move(closed_handler))
        {
            asio::error_code error;
            socket->set_option(asio::ip::tcp::no_delay(true), error);
            REQUIRE(!error, error_key_t::socket_configuration_failed);
            asio::ip::tcp::endpoint peer = socket->remote_endpoint(error);

            if(!error && peer.address().is_loopback())
            {
                try
                {
                    process = make_unique<process_watch>(get_socket_peer_process_id(static_cast<uintptr_t>(socket->native_handle())));
                }
                catch(...)
                {
                }
            }
        }

        void start()
        {
            lock_guard lock(lifecycle_mutex);
            REQUIRE(live.load(), error_key_t::service_stopped);
            REQUIRE(!started, error_key_t::service_already_started);
            started = true;

            try
            {
                asio::post(executor, [self = shared_from_this()]()
                {
                    if(self->stop_if_requested())
                    {
                        return;
                    }

                    try
                    {
                        self->launch(self->run());
                    }
                    catch(...)
                    {
                        self->stop_transport(current_exception());
                    }
                });
            }
            catch(...)
            {
                started = false;
                throw;
            }
        }

        void close() noexcept
        {
            if(!live.exchange(false))
            {
                return;
            }

            try
            {
                bool active;
                {
                    lock_guard lock(lifecycle_mutex);
                    active = started;
                }

                if(!active)
                {
                    stop_transport();
                    return;
                }

                asio::dispatch(executor, [self = shared_from_this()]()
                {
                    self->stop_transport();
                });
            }
            catch(...)
            {
            }
        }

        bool is_connected() const noexcept
        {
            return live.load() && verified.load();
        }

        string get_session_name()
        {
            lock_guard lock(lifecycle_mutex);
            return session_name;
        }

        bool send(const nlohmann::json &message)
        {
            if(!is_connected())
            {
                return false;
            }

            asio::post(executor, [self = shared_from_this(), message]() mutable
            {
                try
                {
                    self->enqueue(move(message));
                }
                catch(...)
                {
                    self->stop_transport(current_exception());
                }
            });

            return true;
        }
};

ipc_connection::ipc_connection(asio::ip::tcp::socket socket, uint64_t session_id, shared_ptr<tls_server> transport, const string &access_credential, message_handler_t message_handler, closed_handler_t closed_handler) : state(make_shared<implementation>(move(socket), session_id, move(transport), access_credential, move(message_handler), move(closed_handler)))
{
}

void ipc_connection::start()
{
    state->start();
}

void ipc_connection::close() noexcept
{
    state->close();
}

ipc_connection::~ipc_connection()
{
    close();
}

bool ipc_connection::is_connected() const noexcept
{
    return state->is_connected();
}

string ipc_connection::get_session_name() const
{
    return state->get_session_name();
}

bool ipc_connection::send(const nlohmann::json &message)
{
    return state->send(message);
}