#include "bootstrap_server.h"
#include "common/protocol_key.h"
#include "bootstrap_connection.h"
#include "common/error.h"
#include "driver/ipc/ipc_transport.h"
#include "driver/ipc/ipc_protocol.h"
#include "serialization/frame_encode.h"
#include "serialization/json_encode.h"
#include <asio/error_code.hpp>
#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <json.hpp>
#include <Windows.h>
#include <Sddl.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#include <system_error>

using namespace std;

class bootstrap_server::implementation
{
    private:
        static constexpr wchar_t BOOTSTRAP_PIPE_NAME[] = L"\\\\.\\pipe\\EasyVROverlayUIEngine.Bootstrap";
        static constexpr wchar_t BOOTSTRAP_MUTEX_NAME[] = L"Local\\EasyVROverlayUIEngine.Engine";
        static constexpr DWORD BOOTSTRAP_BUFFER_SIZE = 4096u;
        static constexpr uint32_t ACCEPT_RETRY_DELAY_MILLISECOND = 250u;
        using work_guard_t = asio::executor_work_guard<asio::io_context::executor_type>;

        using handle_ptr = unique_ptr<void, decltype([](HANDLE value)
        {
            CloseHandle(value);
        })>;

        using security_ptr = unique_ptr<void, decltype([](void *value)
        {
            LocalFree(value);
        })>;

        asio::io_context context;
        work_guard_t work;
        asio::steady_timer accept_retry;
        unordered_map<bootstrap_connection *, shared_ptr<bootstrap_connection>> connection_map;
        bootstrap_connection *listener = nullptr;
        shared_ptr<const vector<uint8_t>> frame;
        security_ptr pipe_security;
        HANDLE instance_mutex = nullptr;
        bool owns_instance = false;
        bool published = false;
        bool shutdown_started = false;
        atomic<bool> closing = false;
        mutex lifecycle_mutex;
        jthread worker;

        static security_ptr create_pipe_security()
        {
            HANDLE raw_token = nullptr;
            REQUIRE(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw_token) != FALSE, error_key_t::bootstrap_publish_failed);
            handle_ptr token(raw_token);
            DWORD extent = 0u;
            GetTokenInformation(token.get(), TokenUser, nullptr, 0u, &extent);
            REQUIRE(extent != 0u, error_key_t::bootstrap_publish_failed);
            vector<uint8_t> buffer(extent);
            REQUIRE(GetTokenInformation(token.get(), TokenUser, buffer.data(), extent, &extent) != FALSE, error_key_t::bootstrap_publish_failed);
            const auto *user = reinterpret_cast<const TOKEN_USER *>(buffer.data());
            LPWSTR sid = nullptr;
            REQUIRE(ConvertSidToStringSidW(user->User.Sid, &sid) != FALSE, error_key_t::bootstrap_publish_failed);
            security_ptr sid_storage(sid);
            auto policy = (wstring(L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;") + sid) + L")S:(ML;;NW;;;ME)";
            PSECURITY_DESCRIPTOR descriptor = nullptr;
            REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptorW(policy.c_str(), SDDL_REVISION_1, &descriptor, nullptr) != FALSE, error_key_t::bootstrap_publish_failed);
            return security_ptr(descriptor);
        }

        void shutdown() noexcept
        {
            if(shutdown_started)
            {
                return;
            }

            shutdown_started = true;
            cancel_timer(accept_retry);
            listener = nullptr;

            while(!connection_map.empty())
            {
                auto entry = connection_map.begin();
                auto connection = move(entry->second);
                connection_map.erase(entry);
                connection->close();
            }

            work.reset();
        }

        void drain() noexcept
        {
            context.restart();

            for(;;)
            {
                try
                {
                    context.run();
                    return;
                }
                catch(...)
                {
                }
            }
        }

        void serve(stop_token stopping) noexcept
        {
            if(!stopping.stop_requested() && !closing.load())
            {
                try
                {
                    context.run();
                }
                catch(...)
                {
                }
            }

            closing = true;
            shutdown();
            drain();
        }

        void retry_accept() noexcept
        {
            if(closing.load())
            {
                return;
            }

            try
            {
                accept_retry.expires_after(chrono::milliseconds(ACCEPT_RETRY_DELAY_MILLISECOND));

                accept_retry.async_wait([this](const asio::error_code &error)
                {
                    if(!error)
                    {
                        accept_again();
                    }
                });
            }
            catch(...)
            {
                closing = true;
                context.stop();
            }
        }

        void handle_connection_closed(bootstrap_connection *connection) noexcept
        {
            bool was_listener = listener == connection;

            if(was_listener)
            {
                listener = nullptr;
            }

            connection_map.erase(connection);

            if(was_listener && !closing.load())
            {
                retry_accept();
            }
        }

        void handle_connection_accepted(bootstrap_connection *connection) noexcept
        {
            if(listener == connection)
            {
                listener = nullptr;
            }

            accept_again();
        }

        void accept_next(bool first)
        {
            DWORD access = PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED;

            if(first)
            {
                access |= static_cast<DWORD>(FILE_FLAG_FIRST_PIPE_INSTANCE);
            }

            if(!pipe_security)
            {
                pipe_security = create_pipe_security();
            }

            SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), pipe_security.get(), FALSE};
            HANDLE pipe = CreateNamedPipeW(BOOTSTRAP_PIPE_NAME, access, ((PIPE_TYPE_BYTE | PIPE_READMODE_BYTE) | PIPE_WAIT) | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES, BOOTSTRAP_BUFFER_SIZE, BOOTSTRAP_BUFFER_SIZE, 0u, &security);
            REQUIRE(pipe != INVALID_HANDLE_VALUE, error_key_t::bootstrap_publish_failed);
            unique_ptr<void, decltype(&CloseHandle)> claimed(pipe, &CloseHandle);
            auto connection = make_shared<bootstrap_connection>(context, reinterpret_cast<uintptr_t>(pipe), frame);
            claimed.release();
            auto key = connection.get();
            connection_map.emplace(key, connection);
            listener = key;

            try
            {
                connection->start([this, key]()
                {
                    handle_connection_accepted(key);
                },

                [this, key]()
                {
                    handle_connection_closed(key);
                });
            }
            catch(...)
            {
                listener = nullptr;
                connection_map.erase(key);
                throw;
            }
        }

        void accept_again() noexcept
        {
            if(closing.load() || (listener != nullptr))
            {
                return;
            }

            try
            {
                accept_next(false);
            }
            catch(...)
            {
                retry_accept();
            }
        }

    public:
        implementation() : work(asio::make_work_guard(context)), accept_retry(context)
        {
            instance_mutex = CreateMutexW(nullptr, FALSE, BOOTSTRAP_MUTEX_NAME);

            if(instance_mutex == nullptr)
            {
                fail(error_key_t::service_lock_failed);
            }

            owns_instance = GetLastError() != static_cast<DWORD>(ERROR_ALREADY_EXISTS);
        }

        void close() noexcept
        {
            lock_guard lock(lifecycle_mutex);

            if(!closing.exchange(true))
            {
                context.stop();
            }

            if(worker.joinable())
            {
                worker.request_stop();
                worker.join();
            }
            else
            {
                shutdown();
                drain();
            }
        }

        ~implementation()
        {
            close();

            if(instance_mutex != nullptr)
            {
                CloseHandle(instance_mutex);
            }
        }

        bool is_owner() const
        {
            return owns_instance;
        }

        void publish(uint16_t port, const string &access_credential, const string &public_key_fingerprint)
        {
            lock_guard lock(lifecycle_mutex);
            REQUIRE(!closing.load(), error_key_t::service_stopped);
            REQUIRE(!published, error_key_t::service_already_started);
            REQUIRE(is_owner(), error_key_t::bootstrap_owned);
            string payload = encode_json(nlohmann::json{{get_common_key(common_key_t::version), IPC_PROTOCOL_VERSION}, {get_response_key(response_key_t::port), port}, {get_response_key(response_key_t::access_credential), access_credential}, {get_response_key(response_key_t::public_key_fingerprint), public_key_fingerprint}, {get_common_key(common_key_t::process_id), GetCurrentProcessId()}});
            auto header = encode_frame_size(static_cast<uint64_t>(payload.size()));
            vector<uint8_t> output(header.begin(), header.end());
            output.insert(output.end(), payload.begin(), payload.end());
            frame = make_shared<const vector<uint8_t>>(move(output));

            try
            {
                accept_next(true);

                worker = jthread([this](stop_token stopping)
                {
                    serve(stopping);
                });

                published = true;
            }
            catch(...)
            {
                closing = true;
                shutdown();
                drain();
                throw;
            }
        }
};

bootstrap_server::bootstrap_server() : state(make_unique<implementation>())
{
}

bootstrap_server::~bootstrap_server() = default;

bool bootstrap_server::is_owner() const
{
    return state->is_owner();
}

void bootstrap_server::publish(uint16_t port, const string &access_credential, const string &public_key_fingerprint)
{
    state->publish(port, access_credential, public_key_fingerprint);
}

void bootstrap_server::close() noexcept
{
    state->close();
}