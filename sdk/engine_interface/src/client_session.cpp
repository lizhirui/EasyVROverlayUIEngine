#include "client_session.h"
#include "easyvrui/localization/require.h"
#include "json_encode.h"
#include "easyvrui/serialization/protocol_key.h"
#include "driver/ipc/service_link.h"
#include "easyvrui/localization/error.h"
#include <json.hpp>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace std;

class client_session::implementation
{
    private:
        static constexpr chrono::seconds HEARTBEAT_INTERVAL{1};
        static constexpr chrono::seconds HEARTBEAT_TIMEOUT{10};
        static constexpr uint32_t OPERATION_TIMEOUT_MILLISECOND = 10000u;
        wire::service_link link;
        mutex state_mutex;
        condition_variable ready;
        deque<vector<uint8_t>> outgoing;
        deque<string> incoming;
        exception_ptr failure;
        chrono::steady_clock::time_point last_received = chrono::steady_clock::now();
        bool live = true;
        jthread reader;
        jthread writer;

        void stop(exception_ptr error = {}, bool discard_incoming = false) noexcept
        {
            {
                lock_guard lock(state_mutex);

                if(discard_incoming)
                {
                    incoming.clear();
                }

                if(!live)
                {
                    return;
                }

                live = false;
                failure = move(error);
                outgoing.clear();
            }

            link.socket.shutdown();
            ready.notify_all();
        }

        void receive_loop() noexcept
        {
            try
            {
                for(;;)
                {
                    auto payload = link.socket.read_payload();

                    if(!payload)
                    {
                        stop();
                        return;
                    }

                    auto message = wire::decode_json(*payload);
                    easyvrui::REQUIRE_TRANSPORT((wire::read_json_unsigned(message.at(easyvrui::get_common_key(easyvrui::common_key_t::session_id))) == link.session_id) && (message.value(easyvrui::get_common_key(easyvrui::common_key_t::session_token), string{}) == link.session_token), easyvrui::language_key_t::invalid_session);
                    auto type = easyvrui::parse_message_type_key(message.at(easyvrui::get_common_key(easyvrui::common_key_t::message_type)).get_ref<const string &>());
                    easyvrui::REQUIRE_TRANSPORT(((type == easyvrui::message_type_key_t::heartbeat) || (type == easyvrui::message_type_key_t::response)) || (type == easyvrui::message_type_key_t::event), easyvrui::language_key_t::invalid_session);

                    if(type == easyvrui::message_type_key_t::response)
                    {
                        wire::read_json_unsigned(message.at("id"));
                        easyvrui::REQUIRE_TRANSPORT(message.at("ok").is_boolean(), easyvrui::language_key_t::invalid_session);
                    }
                    else if(type == easyvrui::message_type_key_t::event)
                    {
                        easyvrui::REQUIRE_TRANSPORT(message.at("event_type").is_string(), easyvrui::language_key_t::invalid_session);
                    }
                    {
                        lock_guard lock(state_mutex);

                        if(!live)
                        {
                            return;
                        }

                        last_received = chrono::steady_clock::now();

                        if(type != easyvrui::message_type_key_t::heartbeat)
                        {
                            incoming.push_back(move(*payload));
                        }
                    }

                    ready.notify_all();
                }
            }
            catch(...)
            {
                stop(current_exception());
            }
        }

        void send_loop() noexcept
        {
            try
            {
                auto next_heartbeat = chrono::steady_clock::now();

                for(;;)
                {
                    vector<uint8_t> payload;
                    bool heartbeat = false;
                    {
                        unique_lock lock(state_mutex);

                        ready.wait_until(lock, next_heartbeat, [&]()
                        {
                            return !live || !outgoing.empty();
                        });

                        if(!live)
                        {
                            return;
                        }

                        auto now = chrono::steady_clock::now();
                        easyvrui::REQUIRE_TRANSPORT((now - last_received) < HEARTBEAT_TIMEOUT, easyvrui::language_key_t::heartbeat_timeout);
                        heartbeat = now >= next_heartbeat;

                        if(heartbeat)
                        {
                            next_heartbeat = now + HEARTBEAT_INTERVAL;
                        }
                        else
                        {
                            payload = move(outgoing.front());
                            outgoing.pop_front();
                        }
                    }

                    if(heartbeat)
                    {
                        easyvrui::REQUIRE_TRANSPORT(link.socket.write(nlohmann::json{{easyvrui::get_common_key(easyvrui::common_key_t::message_type), easyvrui::get_message_type_key(easyvrui::message_type_key_t::heartbeat)}, {easyvrui::get_common_key(easyvrui::common_key_t::session_id), link.session_id}, {easyvrui::get_common_key(easyvrui::common_key_t::session_token), link.session_token}}), easyvrui::language_key_t::service_disconnected);
                    }
                    else
                    {
                        easyvrui::REQUIRE_TRANSPORT(link.socket.write_payload(payload), easyvrui::language_key_t::service_disconnected);
                    }
                }
            }
            catch(...)
            {
                stop(current_exception());
            }
        }

    public:
        explicit implementation(const u32string &session_name) : link(session_name)
        {
            link.socket.set_timeout(OPERATION_TIMEOUT_MILLISECOND);

            try
            {
                reader = jthread([this]()
                {
                    receive_loop();
                });

                writer = jthread([this]()
                {
                    send_loop();
                });
            }
            catch(...)
            {
                stop({}, true);
                throw;
            }
        }

        ~implementation()
        {
            stop({}, true);
        }

        string get_identity() const
        {
            return wire::encode_json(nlohmann::json{{easyvrui::get_common_key(easyvrui::common_key_t::session_id), link.session_id}, {easyvrui::get_common_key(easyvrui::common_key_t::session_token), link.session_token}, {easyvrui::get_common_key(easyvrui::common_key_t::process_id), link.server_process_id}});
        }

        optional<string> receive()
        {
            unique_lock lock(state_mutex);

            ready.wait(lock, [&]()
            {
                return !live || !incoming.empty();
            });

            if(!incoming.empty())
            {
                auto result = move(incoming.front());
                incoming.pop_front();
                return result;
            }

            if(failure)
            {
                rethrow_exception(failure);
            }

            return nullopt;
        }

        void send(span<const uint8_t> byte_buffer)
        {
            {
                lock_guard lock(state_mutex);

                if(!live)
                {
                    if(failure)
                    {
                        rethrow_exception(failure);
                    }

                    throw easyvrui::localized_runtime_error(easyvrui::language_key_t::service_disconnected);
                }

                outgoing.emplace_back(byte_buffer.begin(), byte_buffer.end());
            }

            ready.notify_all();
        }

        void shutdown() noexcept
        {
            stop({}, true);
        }
};

client_session::client_session(const u32string &session_name) : state(make_unique<implementation>(session_name))
{
}

client_session::~client_session() = default;

string client_session::get_identity() const
{
    return state->get_identity();
}

optional<string> client_session::receive()
{
    return state->receive();
}

void client_session::send(span<const uint8_t> byte_buffer)
{
    state->send(byte_buffer);
}

void client_session::shutdown() noexcept
{
    state->shutdown();
}