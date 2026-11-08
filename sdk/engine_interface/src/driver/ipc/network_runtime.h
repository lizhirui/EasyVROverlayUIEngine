#pragma once

#include "engine_interface_api.h"
#include <cstdint>

namespace wire
{
    class network_runtime
    {
        private:
            static constexpr uint8_t WINSOCK_MAJOR_VERSION = 2u;
            static constexpr uint8_t WINSOCK_MINOR_VERSION = 2u;

        public:
            ENGINE_INTERFACE_API network_runtime();
            network_runtime(const network_runtime &) = delete;
            ENGINE_INTERFACE_API ~network_runtime();
            network_runtime &operator=(const network_runtime &) = delete;
    };
}