#include "connection.h"
#include "easyvr/serialization/protocol_key.h"
#include "engine_interface.h"
#include "localization/request_error.h"
#include "common/error.h"
#include "serialization/error_encode.h"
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

namespace easyvr
{
    using namespace std;

    class connection::implementation
    {
        private:
            friend class connection;
            void *client = nullptr;
            json identity;
            uint64_t next_id = 1u;
            jthread reader;
            mutex gate;
            condition_variable ready;
            deque<json> message_list;
            deque<function<void()>> callback_list;
            unordered_map<uint64_t, function<void(const json &)>> pending;
            exception_ptr failure;
            bool disconnected = false;
            bool accept_callback_flag = true;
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

            class cleanup_queue
            {
                private:
                    mutex gate;
                    condition_variable ready;
                    deque<shared_ptr<implementation>> item_list;
                    bool stopping = false;
                    jthread worker;

                    cleanup_queue() : worker([this]()
                    {
                        run_cleanup();

                    })
                    {
                    }

                    void run_cleanup()
                    {
                        while(true)
                        {
                            shared_ptr<implementation> item;
                            {
                                unique_lock lock(gate);

                                ready.wait(lock, [this]()
                                {
                                    return stopping || !item_list.empty();
                                });

                                if(item_list.empty())
                                {
                                    return;
                                }

                                item = move(item_list.front());
                                item_list.pop_front();
                            }

                            if(item->reader.joinable())
                            {
                                item->reader.join();
                            }

                            engine_interface_close(item->client);
                            item->client = nullptr;
                        }
                    }

                public:
                    ~cleanup_queue()
                    {
                        {
                            lock_guard lock(gate);
                            stopping = true;
                        }

                        ready.notify_one();
                        worker.join();
                    }

                    static cleanup_queue &get_current()
                    {
                        static cleanup_queue queue;
                        return queue;
                    }

                    void post_cleanup(shared_ptr<implementation> item)
                    {
                        {
                            lock_guard lock(gate);
                            item_list.push_back(move(item));
                        }

                        ready.notify_one();
                    }
            };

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

        public:
            implementation() = default;
    };

    connection::connection() : state(make_shared<implementation>())
    {
    }

    connection::~connection()
    {
        close();
    }

    void connection::open()
    {
        state->require_owner();

        if(state->client != nullptr)
        {
            return;
        }

        if(engine_interface_open(&state->client) != 0)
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
            implementation::cleanup_queue::get_current();
            {
                lock_guard lock(state->gate);
                state->disconnected = false;
                state->failure = nullptr;
                state->accept_callback_flag = true;
                state->clear_message_queue();
            }

            state->reader = jthread([owner = state](stop_token stop)
            {
                owner->receive_message_list(stop);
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

        if(state->reader.joinable())
        {
            state->reader.join();
        }

        engine_interface_close(state->client);
        state->client = nullptr;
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

        auto retired = move(state);
        deque<function<void()>> abandoned;
        {
            lock_guard lock(retired->gate);
            retired->accept_callback_flag = false;
            retired->disconnected = true;
            abandoned.swap(retired->callback_list);
        }

        retired->ready.notify_all();
        retired->pending.clear();

        if(retired->client == nullptr)
        {
            return;
        }

        retired->reader.request_stop();
        engine_interface_shutdown(retired->client);
        implementation::cleanup_queue::get_current().post_cleanup(move(retired));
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

        auto deadline = chrono::steady_clock::now() + timeout;

        while(!result->ready)
        {
            pump();

            if(result->ready)
            {
                break;
            }

            if(chrono::steady_clock::now() >= deadline)
            {
                state->pending.erase(id);
                fail(error_key_t::service_request_timeout);
            }

            REQUIRE(get_connected(), error_key_t::service_disconnected);
            wait_until(deadline);
        }

        if(!result->response.value(get_response_key(response_key_t::ok), false))
        {
            implementation::throw_request_error(result->response.value(get_response_key(response_key_t::error), json::object()));
        }

        return result->response.value(get_response_key(response_key_t::value), json(nullptr));
    }

    void connection::post(function<void()> callback)
    {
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

    void connection::pump()
    {
        state->require_owner();
        size_t message_count = 0u;
        size_t callback_count = 0u;
        exception_ptr failure;
        {
            lock_guard lock(state->gate);
            message_count = state->message_list.size();
            callback_count = state->callback_list.size();
            failure = state->failure;
        }

        for(size_t index = 0u;index < message_count;index++)
        {
            json message;
            {
                lock_guard lock(state->gate);

                if(state->message_list.empty())
                {
                    break;
                }

                message = state->take_front_message();
            }

            if(message.value(get_common_key(common_key_t::message_type), string()) == get_message_type_key(message_type_key_t::response))
            {
                auto found = state->pending.find(message.value(get_common_key(common_key_t::id), uint64_t{}));

                if(found != state->pending.end())
                {
                    auto callback = move(found->second);
                    state->pending.erase(found);
                    callback(message);
                }
            }
            else if(event_callback)
            {
                event_callback(message);
            }
        }

        for(size_t index = 0u;index < callback_count;index++)
        {
            function<void()> callback;
            {
                lock_guard lock(state->gate);

                if(!state->accept_callback_flag || state->callback_list.empty())
                {
                    break;
                }

                callback = move(state->callback_list.front());
                state->callback_list.pop_front();
            }

            callback();
        }

        if(failure)
        {
            rethrow_exception(failure);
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