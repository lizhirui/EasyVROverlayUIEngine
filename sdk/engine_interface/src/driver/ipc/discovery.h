#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace wire
{
    using std::optional;
    using std::string;

    struct service_descriptor_t
    {
        string host;
        uint16_t port = 0u;
        string access_credential;
        string public_key_fingerprint;
        uint32_t process_id = 0u;
        bool local = false;
    };

    ENGINE_INTERFACE_API uint32_t get_current_process_id();
    ENGINE_INTERFACE_API optional<service_descriptor_t> get_remote_descriptor(const std::vector<std::wstring> &argument_list);
    ENGINE_INTERFACE_API bool is_remote_service_configured();
    ENGINE_INTERFACE_API optional<service_descriptor_t> discover_service();
    ENGINE_INTERFACE_API void launch_service();
}