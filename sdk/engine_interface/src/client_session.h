#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

class client_session
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        ENGINE_INTERFACE_API explicit client_session(const std::u32string &session_name);
        client_session(const client_session &) = delete;
        ENGINE_INTERFACE_API ~client_session();
        client_session &operator=(const client_session &) = delete;
        ENGINE_INTERFACE_API std::string get_identity() const;
        ENGINE_INTERFACE_API std::optional<std::string> receive();
        ENGINE_INTERFACE_API void send(std::span<const uint8_t> byte_buffer);
        ENGINE_INTERFACE_API void shutdown() noexcept;
};