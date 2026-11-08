#pragma once

#include "engine_interface_api.h"
#include <json.hpp>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace wire
{
    using std::optional;
    using std::span;
    using std::string;
    using std::unique_ptr;

    class channel
    {
        private:
            class implementation;
            unique_ptr<implementation> state;

            explicit channel(uintptr_t native);

        public:
            ENGINE_INTERFACE_API channel();
            ENGINE_INTERFACE_API channel(channel &&other) noexcept;
            channel(const channel &) = delete;
            ENGINE_INTERFACE_API ~channel();
            ENGINE_INTERFACE_API channel &operator=(channel &&other) noexcept;
            channel &operator=(const channel &) = delete;
            ENGINE_INTERFACE_API bool is_valid() const noexcept;
            ENGINE_INTERFACE_API static channel connect(const string &host, uint16_t port, const string &public_key_fingerprint);
            ENGINE_INTERFACE_API optional<string> read_payload() const;
            ENGINE_INTERFACE_API optional<nlohmann::json> read() const;
            ENGINE_INTERFACE_API bool write_payload(span<const uint8_t> message) const;
            ENGINE_INTERFACE_API bool write_text(const string &message) const;
            ENGINE_INTERFACE_API bool write(const nlohmann::json &message) const;
            ENGINE_INTERFACE_API void set_timeout(uint32_t timeout_millisecond) const;
            ENGINE_INTERFACE_API void set_deadline(uint32_t timeout_millisecond) const;
            ENGINE_INTERFACE_API void shutdown() const noexcept;
            ENGINE_INTERFACE_API void close() noexcept;
            ENGINE_INTERFACE_API bool wait_readable(uint32_t timeout_millisecond) const;
    };
}