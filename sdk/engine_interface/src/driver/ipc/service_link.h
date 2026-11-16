#pragma once

#include "easyvrui/serialization/protocol_key.h"
#include "engine_interface_api.h"
#include "channel.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace wire
{
    using std::function;
    using std::string;
    using std::u32string;

    class service_link
    {
        private:
            static constexpr uint32_t ENDPOINT_PROTOCOL_VERSION = 1u;
            static constexpr uint32_t AUTHENTICATION_TIMEOUT_MILLISECOND = 5000u;
            static constexpr size_t NONCE_BYTE_COUNT = 32u;
            static constexpr std::chrono::seconds SERVICE_START_TIMEOUT{15};
            static constexpr std::chrono::milliseconds SERVICE_RETRY_DELAY{20};
            static constexpr char AUTHENTICATION_CONTEXT[] = "easyvrui-ipc-auth-v1";

            static string build_authentication_message(const string &client_nonce, const string &server_nonce);

        public:
            channel socket;
            uint64_t session_id = 0u;
            uint32_t server_process_id = 0u;
            string session_token;

            ENGINE_INTERFACE_API service_link(const u32string &session_name, function<bool()> cancelled = nullptr);
    };
}