#include "network_runtime.h"
#include "easyvrui/localization/require.h"
#include "wire.h"
#include "easyvrui/localization/error.h"
#include <winsock2.h>

namespace wire
{
    network_runtime::network_runtime()
    {
        WSADATA data{};
        easyvrui::REQUIRE_TRANSPORT(WSAStartup(MAKEWORD(WINSOCK_MAJOR_VERSION, WINSOCK_MINOR_VERSION), &data) == 0, easyvrui::language_key_t::winsock_initialization_failed);
    }

    network_runtime::~network_runtime()
    {
        WSACleanup();
    }

    void initialize()
    {
        static network_runtime runtime;
    }
}