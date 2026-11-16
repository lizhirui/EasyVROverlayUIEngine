#include "connection.h"
#include "easyvrui/internal/value_support.h"
#include "easyvrui/serialization/protocol_key.h"
#include "engine_interface.h"
#include "localization/request_error.h"
#include "common/error.h"
#include "common/text_encoding.h"
#include "driver/process/application_environment.h"
#include "driver/process/module_lifetime.h"
#include "serialization/error_encode.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace easyvrui
{
    using namespace std;

    class connection::implementation
    {
        private:
            friend class connection;
#if !defined(ENGINE_INTERFACE_STATIC)
            module_lifetime module_guard;

#endif

            void *client = nullptr;
            json identity;
            u32string session_name;
            uint64_t next_id = 1u;
            uint64_t session_generation = 0u;
            jthread reader;
            mutex gate;
            condition_variable ready;
            deque<json> message_list;
            deque<function<void()>> callback_list;
            unordered_map<uint64_t, function<void(const json &)>> pending;
            exception_ptr failure;
            bool disconnected = false;
            bool accept_callback_flag = true;
            bool cleanup_requested = false;
            static constexpr chrono::seconds DRAIN_TIMEOUT{15};
            thread::id owner = this_thread::get_id();

            void enqueue_message(json message)
            {
                message_list.push_back(move(message));
            }

            json take_front_message()
            {
                json result = move(message_list.front());
                message_list.pop_front();
                return result;
            }

            void clear_message_queue()
            {
                message_list.clear();
            }

            uint64_t get_session_generation()
            {
                lock_guard lock(gate);
                return session_generation;
            }

            void require_owner() const
            {
                REQUIRE(owner == this_thread::get_id(), error_key_t::owning_thread_required);
            }

            [[noreturn]] static void throw_request_error(const json &error_detail)
            {
                string key(get_language_key(error_key_t::operation_failed));
                string message;
                vector<string> argument_list;
                error_diagnostic diagnostic;

                if(error_detail.is_object())
                {
                    if(auto field = error_detail.find(get_common_key(common_key_t::language_key)); (field != error_detail.end()) && field->is_string())
                    {
                        key = field->get<string>();
                    }

                    if(auto field = error_detail.find(get_common_key(common_key_t::message)); (field != error_detail.end()) && field->is_string())
                    {
                        message = field->get<string>();
                    }

                    if(auto field = error_detail.find(get_common_key(common_key_t::argument_list)); (field != error_detail.end()) && field->is_array())
                    {
                        for(const auto &argument : *field)
                        {
                            if(argument.is_string())
                            {
                                argument_list.push_back(argument.get<string>());
                            }
                        }
                    }

                    diagnostic = decode_error_diagnostic(error_detail.value(get_common_key(common_key_t::diagnostic), json::object()));
                }

                throw request_error(std::move(key), std::move(message), std::move(argument_list), std::move(diagnostic));
            }

            [[noreturn]] static void throw_native_error()
            {
                const char *error_detail = engine_interface_get_last_error();
                throw_request_error(json::parse((error_detail == nullptr) ? "{}" : error_detail, nullptr, false));
            }

            json read_buffer(engine_interface_buffer_t &buffer)
            {
                try
                {
                    auto result = json::parse(buffer.data, buffer.data + buffer.size, nullptr, false);
                    engine_interface_release_buffer(&buffer);
                    REQUIRE(result.is_object(), error_key_t::operation_failed);
                    return result;
                }
                catch(...)
                {
                    engine_interface_release_buffer(&buffer);
                    throw;
                }
            }

            void receive_message_list(stop_token stop)
            {
                try
                {
                    while(!stop.stop_requested())
                    {
                        engine_interface_buffer_t buffer;
                        int32_t status = engine_interface_receive(client, &buffer);

                        if(stop.stop_requested())
                        {
                            if(status == 0)
                            {
                                engine_interface_release_buffer(&buffer);
                            }

                            return;
                        }

                        if(status < 0)
                        {
                            throw_native_error();
                        }

                        if(status > 0)
                        {
                            fail(error_key_t::service_disconnected);
                        }

                        auto message = read_buffer(buffer);
                        {
                            lock_guard lock(gate);
                            enqueue_message(move(message));
                        }

                        ready.notify_all();
                    }
                }
                catch(...)
                {
                    {
                        lock_guard lock(gate);
                        failure = current_exception();
                        disconnected = true;
                    }

                    ready.notify_all();
                }
            }

            void release_client()
            {
                {
                    unique_lock lock(gate);

                    ready.wait(lock, [this]()
                    {
                        return cleanup_requested;
                    });
                }

                engine_interface_close(client);
                {
                    lock_guard lock(gate);
                    client = nullptr;
                }
            }

        public:
            implementation() = default;

            ~implementation()
            {
                if(client != nullptr)
                {
                    engine_interface_close(client);
                }
            }
    };

    connection::connection() : state(make_shared<implementation>())
    {
    }

    connection::~connection()
    {
        close();
    }

    void connection::set_session_name(const u32string &session_name)
    {
        state->require_owner();
        REQUIRE(!session_name.empty() && (session_name.find(U'\0') == u32string::npos), error_key_t::name_invalid);

        if(state->client != nullptr)
        {
            REQUIRE(session_name == state->session_name, error_key_t::name_invalid);
            return;
        }

        state->session_name = session_name;
    }

    const u32string &connection::get_session_name() const
    {
        return state->session_name;
    }

    void connection::open()
    {
        state->require_owner();

        if(state->client != nullptr)
        {
            return;
        }

        REQUIRE(!state->session_name.empty(), error_key_t::name_invalid);

        if(engine_interface_open(state->session_name.data(), state->session_name.size(), &state->client) != 0)
        {
            implementation::throw_native_error();
        }

        try
        {
            engine_interface_buffer_t identity;

            if(engine_interface_get_identity(state->client, &identity) != 0)
            {
                implementation::throw_native_error();
            }

            state->identity = state->read_buffer(identity);
            {
                lock_guard lock(state->gate);
                state->disconnected = false;
                state->failure = nullptr;
                state->accept_callback_flag = true;
                state->cleanup_requested = false;
                state->clear_message_queue();
            }

            state->reader = jthread([owner = state](stop_token stop)
            {
                owner->receive_message_list(stop);
                owner->release_client();
            });
        }
        catch(...)
        {
            engine_interface_close(state->client);
            state->client = nullptr;
            throw;
        }
    }

    void connection::close()
    {
        if(!state)
        {
            return;
        }

        deque<function<void()>> abandoned;
        {
            lock_guard lock(state->gate);
            state->accept_callback_flag = false;
            state->disconnected = true;
            state->session_generation++;
            abandoned.swap(state->callback_list);
        }

        state->ready.notify_all();

        if(state->client == nullptr)
        {
            state->pending.clear();
            return;
        }

        state->reader.request_stop();
        engine_interface_shutdown(state->client);
        {
            lock_guard lock(state->gate);
            state->cleanup_requested = true;
        }

        state->ready.notify_all();

        if(state->reader.joinable())
        {
            state->reader.join();
        }

        state->pending.clear();
        {
            lock_guard lock(state->gate);
            state->clear_message_queue();
            state->failure = nullptr;
        }
    }

    void connection::retire_connection()
    {
        if(!state)
        {
            return;
        }

        auto retired = state;
        deque<function<void()>> abandoned;
        {
            lock_guard lock(retired->gate);
            retired->accept_callback_flag = false;
            retired->disconnected = true;
            retired->session_generation++;
            abandoned.swap(retired->callback_list);
        }

        retired->ready.notify_all();
        auto pending = move(retired->pending);
        retired->pending.clear();
        abandoned.clear();
        pending.clear();
        event_callback = {};
        state.reset();

        if(retired->client == nullptr)
        {
            return;
        }

        retired->reader.request_stop();
        engine_interface_shutdown(retired->client);

        if(retired->reader.joinable())
        {
            retired->reader.detach();
        }
        {
            lock_guard lock(retired->gate);
            retired->cleanup_requested = true;
        }

        retired->ready.notify_all();
    }

    bool connection::get_connected() const
    {
        lock_guard lock(state->gate);
        return (state->client != nullptr) && !state->disconnected;
    }

    uint64_t connection::send(json message, function<void(const json &)> completion)
    {
        state->require_owner();
        open();
        uint64_t id = state->next_id++;
        message[get_common_key(common_key_t::message_type)] = get_message_type_key(message_type_key_t::request);
        message[get_common_key(common_key_t::id)] = id;
        message[get_common_key(common_key_t::session_id)] = state->identity.at(get_common_key(common_key_t::session_id));
        message[get_common_key(common_key_t::session_token)] = state->identity.at(get_common_key(common_key_t::session_token));
        auto byte_buffer = encode_json(message);

        if(completion)
        {
            state->pending.emplace(id, move(completion));
        }

        if(engine_interface_send(state->client, reinterpret_cast<const uint8_t *>(byte_buffer.data()), byte_buffer.size()) != 0)
        {
            state->pending.erase(id);
            implementation::throw_native_error();
        }

        return id;
    }

    json connection::get_response_value(const json &response)
    {
        if(!response.value(get_response_key(response_key_t::ok), false))
        {
            implementation::throw_request_error(response.value(get_response_key(response_key_t::error), json::object()));
        }

        return response.value(get_response_key(response_key_t::value), json(nullptr));
    }

    json connection::request(json message, chrono::milliseconds timeout)
    {
        struct request_state_t
        {
            bool ready = false;
            json response;
        };

        auto result = make_shared<request_state_t>();

        uint64_t id = send(move(message), [result](const json &response)
        {
            result->response = response;
            result->ready = true;
        });

        auto owner = state;
        const auto GENERATION = owner->get_session_generation();
        auto now = chrono::steady_clock::now();
        auto maximum_timeout = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::time_point::max() - now);
        auto deadline = (timeout >= maximum_timeout) ? chrono::steady_clock::time_point::max() : (now + max(timeout, chrono::milliseconds::zero()));

        try
        {
            while(!result->ready)
            {
                auto failure = pump_message_list();

                if(result->ready)
                {
                    break;
                }

                if(failure)
                {
                    rethrow_exception(failure);
                }

                REQUIRE(owner->get_session_generation() == GENERATION, error_key_t::service_disconnected);

                if(chrono::steady_clock::now() >= deadline)
                {
                    fail(error_key_t::service_request_timeout);
                }

                wait_until(deadline);
            }
        }
        catch(...)
        {
            owner->pending.erase(id);
            throw;
        }

        return get_response_value(result->response);
    }

    void connection::post(function<void()> callback)
    {
        REQUIRE(static_cast<bool>(callback), error_key_t::callable_required, "post");
        lock_guard lock(state->gate);

        if(state->accept_callback_flag)
        {
            state->callback_list.push_back(move(callback));
            state->ready.notify_all();
        }
    }

    function<void(function<void()>)> connection::get_dispatcher() const
    {
        weak_ptr<implementation> owner = state;

        return [owner](function<void()> callback)
        {
            REQUIRE(static_cast<bool>(callback), error_key_t::callable_required, "dispatcher");

            if(auto dispatcher = owner.lock())
            {
                lock_guard lock(dispatcher->gate);

                if(dispatcher->accept_callback_flag)
                {
                    dispatcher->callback_list.push_back(move(callback));
                    dispatcher->ready.notify_all();
                }
            }
        };
    }

    exception_ptr connection::pump_message_list()
    {
        auto owner = state;
        owner->require_owner();
        uint64_t generation = 0u;
        size_t message_count = 0u;
        size_t callback_count = 0u;
        exception_ptr failure;
        {
            lock_guard lock(owner->gate);
            generation = owner->session_generation;
            message_count = owner->message_list.size();
            callback_count = owner->callback_list.size();
            failure = owner->failure;
        }

        for(size_t index = 0u;index < message_count;index++)
        {
            json message;
            {
                lock_guard lock(owner->gate);

                if(owner->session_generation != generation)
                {
                    return {};
                }

                if(owner->message_list.empty())
                {
                    break;
                }

                message = owner->take_front_message();
            }

            if(parse_message_type_key(message.value(get_common_key(common_key_t::message_type), string())) == message_type_key_t::response)
            {
                auto found = owner->pending.find(message.value(get_common_key(common_key_t::id), uint64_t{}));

                if(found != owner->pending.end())
                {
                    auto callback = move(found->second);
                    owner->pending.erase(found);
                    callback(message);
                }
            }
            else if(auto callback = event_callback)
            {
                callback(message);
            }
        }

        for(size_t index = 0u;index < callback_count;index++)
        {
            function<void()> callback;
            {
                lock_guard lock(owner->gate);

                if(owner->session_generation != generation)
                {
                    return {};
                }

                if(!owner->accept_callback_flag || owner->callback_list.empty())
                {
                    break;
                }

                callback = move(owner->callback_list.front());
                owner->callback_list.pop_front();
            }

            callback();
        }
        {
            lock_guard lock(owner->gate);

            if(owner->session_generation != generation)
            {
                return {};
            }
        }

        return failure;
    }

    void connection::pump()
    {
        if(auto failure = pump_message_list())
        {
            rethrow_exception(failure);
        }
    }

    void connection::drain()
    {
        auto owner = state;
        owner->require_owner();
        const auto DEADLINE = chrono::steady_clock::now() + implementation::DRAIN_TIMEOUT;
        exception_ptr first_failure;

        for(;;)
        {
            bool has_callback;
            {
                lock_guard lock(owner->gate);
                has_callback = !owner->callback_list.empty();
            }

            if(owner->pending.empty() && !has_callback)
            {
                break;
            }

            exception_ptr failure;

            try
            {
                failure = pump_message_list();
            }
            catch(...)
            {
                if(!first_failure)
                {
                    first_failure = current_exception();
                }
            }

            if(!failure && (chrono::steady_clock::now() >= DEADLINE))
            {
                failure = make_exception_ptr(engine_error(error_key_t::service_request_timeout));
            }

            if(failure)
            {
                if(!first_failure)
                {
                    first_failure = failure;
                }

                json error;

                try
                {
                    rethrow_exception(failure);
                }
                catch(const exception &detail)
                {
                    error = encode_error_payload(detail);
                }
                catch(...)
                {
                    error = json{{get_common_key(common_key_t::language_key), get_language_key(error_key_t::operation_failed)}};
                }

                auto pending = move(owner->pending);
                owner->pending.clear();

                for(auto &[id, callback] : pending)
                {
                    try
                    {
                        callback(json{{get_common_key(common_key_t::message_type), get_message_type_key(message_type_key_t::response)}, {get_common_key(common_key_t::id), id}, {get_response_key(response_key_t::ok), false}, {get_response_key(response_key_t::error), error}});
                    }
                    catch(...)
                    {
                        if(!first_failure)
                        {
                            first_failure = current_exception();
                        }
                    }
                }
            }

            bool work_ready;
            {
                lock_guard lock(owner->gate);
                work_ready = !owner->message_list.empty() || !owner->callback_list.empty();
            }

            if(!owner->pending.empty() && !work_ready)
            {
                wait_until(DEADLINE);
            }
        }

        if(first_failure)
        {
            rethrow_exception(first_failure);
        }
    }

    void connection::wait_until(optional<chrono::steady_clock::time_point> deadline)
    {
        state->require_owner();
        unique_lock lock(state->gate);

        auto get_ready = [this]()
        {
            return ((!state->message_list.empty() || !state->callback_list.empty()) || state->disconnected) || !state->accept_callback_flag;
        };

        if(deadline)
        {
            state->ready.wait_until(lock, *deadline, get_ready);
        }
        else
        {
            state->ready.wait(lock, get_ready);
        }
    }
}