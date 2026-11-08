#include "ipc_transport.h"
#include "common/error.h"
#include <asio/steady_timer.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <Windows.h>
#include <iphlpapi.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace std;

class ipc_socket_owner_query
{
    private:
        sockaddr_storage local{};
        sockaddr_storage peer{};
        uint32_t family = 0u;

        static bool is_scoped_address(const IN6_ADDR &address)
        {
            return IN6_IS_ADDR_LINKLOCAL(&address) || IN6_IS_ADDR_SITELOCAL(&address);
        }

        static bool is_ipv6_endpoint_matching(const uint8_t *address, uint32_t scope_id, uint32_t port, const sockaddr_in6 &endpoint)
        {
            bool address_match = memcmp(address, &endpoint.sin6_addr, sizeof(endpoint.sin6_addr)) == 0;
            bool port_match = static_cast<uint16_t>(port) == endpoint.sin6_port;
            bool scope_match = !is_scoped_address(endpoint.sin6_addr) || (ntohl(scope_id) == endpoint.sin6_scope_id);
            return (address_match && port_match) && scope_match;
        }

        void normalize_mapped_endpoint()
        {
            if(family != static_cast<uint32_t>(AF_INET6))
            {
                return;
            }

            auto &local_ipv6 = reinterpret_cast<sockaddr_in6 &>(local);
            auto &peer_ipv6 = reinterpret_cast<sockaddr_in6 &>(peer);

            if(!IN6_IS_ADDR_V4MAPPED(&local_ipv6.sin6_addr) || !IN6_IS_ADDR_V4MAPPED(&peer_ipv6.sin6_addr))
            {
                return;
            }

            sockaddr_in local_ipv4{};
            sockaddr_in peer_ipv4{};
            local_ipv4.sin_family = AF_INET;
            local_ipv4.sin_port = local_ipv6.sin6_port;
            peer_ipv4.sin_family = AF_INET;
            peer_ipv4.sin_port = peer_ipv6.sin6_port;
            const size_t IPV4_ADDRESS_OFFSET = sizeof(IN6_ADDR) - sizeof(IN_ADDR);
            memcpy(&local_ipv4.sin_addr, local_ipv6.sin6_addr.u.Byte + IPV4_ADDRESS_OFFSET, sizeof(IN_ADDR));
            memcpy(&peer_ipv4.sin_addr, peer_ipv6.sin6_addr.u.Byte + IPV4_ADDRESS_OFFSET, sizeof(IN_ADDR));
            local = {};
            peer = {};
            memcpy(&local, &local_ipv4, sizeof(local_ipv4));
            memcpy(&peer, &peer_ipv4, sizeof(peer_ipv4));
            family = static_cast<uint32_t>(AF_INET);
        }

        vector<uint8_t> read_owner_table() const
        {
            ULONG byte_count = 0u;
            DWORD status = GetExtendedTcpTable(nullptr, &byte_count, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0u);
            vector<uint8_t> buffer;

            while(status == static_cast<DWORD>(ERROR_INSUFFICIENT_BUFFER))
            {
                buffer.resize(static_cast<size_t>(byte_count));
                byte_count = static_cast<ULONG>(buffer.size());
                status = GetExtendedTcpTable(buffer.data(), &byte_count, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0u);
            }

            REQUIRE((status == static_cast<DWORD>(NO_ERROR)) && !buffer.empty(), error_key_t::socket_owner_table_failed);
            return buffer;
        }

        uint32_t get_ipv4_peer_process_id(const vector<uint8_t> &buffer) const
        {
            const auto &local_ipv4 = reinterpret_cast<const sockaddr_in &>(local);
            const auto &peer_ipv4 = reinterpret_cast<const sockaddr_in &>(peer);
            const auto *table = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID *>(buffer.data());
            size_t entry_count = static_cast<size_t>(table->dwNumEntries);

            for(size_t index = 0u;index < entry_count;index++)
            {
                const auto &row = table->table[index];
                bool local_match = (row.dwLocalAddr == peer_ipv4.sin_addr.s_addr) && (static_cast<uint16_t>(row.dwLocalPort) == peer_ipv4.sin_port);
                bool remote_match = (row.dwRemoteAddr == local_ipv4.sin_addr.s_addr) && (static_cast<uint16_t>(row.dwRemotePort) == local_ipv4.sin_port);

                if((local_match && remote_match) && (row.dwState == static_cast<DWORD>(MIB_TCP_STATE_ESTAB)))
                {
                    return static_cast<uint32_t>(row.dwOwningPid);
                }
            }

            fail(error_key_t::socket_owner_unknown);
        }

        uint32_t get_ipv6_peer_process_id(const vector<uint8_t> &buffer) const
        {
            const auto &local_ipv6 = reinterpret_cast<const sockaddr_in6 &>(local);
            const auto &peer_ipv6 = reinterpret_cast<const sockaddr_in6 &>(peer);
            const auto *table = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID *>(buffer.data());
            size_t entry_count = static_cast<size_t>(table->dwNumEntries);

            for(size_t index = 0u;index < entry_count;index++)
            {
                const auto &row = table->table[index];
                bool local_match = is_ipv6_endpoint_matching(row.ucLocalAddr, static_cast<uint32_t>(row.dwLocalScopeId), static_cast<uint32_t>(row.dwLocalPort), peer_ipv6);
                bool remote_match = is_ipv6_endpoint_matching(row.ucRemoteAddr, static_cast<uint32_t>(row.dwRemoteScopeId), static_cast<uint32_t>(row.dwRemotePort), local_ipv6);

                if((local_match && remote_match) && (row.dwState == static_cast<DWORD>(MIB_TCP_STATE_ESTAB)))
                {
                    return static_cast<uint32_t>(row.dwOwningPid);
                }
            }

            fail(error_key_t::socket_owner_unknown);
        }

    public:
        explicit ipc_socket_owner_query(uintptr_t socket)
        {
            SOCKET native_socket = static_cast<SOCKET>(socket);
            int32_t local_size = static_cast<int32_t>(sizeof(local));
            int32_t peer_size = static_cast<int32_t>(sizeof(peer));
            REQUIRE((getsockname(native_socket, reinterpret_cast<sockaddr *>(&local), &local_size) == 0) && (getpeername(native_socket, reinterpret_cast<sockaddr *>(&peer), &peer_size) == 0), error_key_t::connection_endpoint_inspection);
            family = static_cast<uint32_t>(local.ss_family);
            REQUIRE(local.ss_family == peer.ss_family, error_key_t::connection_endpoint_inspection);
            REQUIRE((family == static_cast<uint32_t>(AF_INET)) || (family == static_cast<uint32_t>(AF_INET6)), error_key_t::connection_endpoint_inspection);
            normalize_mapped_endpoint();
        }

        uint32_t get_peer_process_id() const
        {
            auto buffer = read_owner_table();

            if(family == static_cast<uint32_t>(AF_INET))
            {
                return get_ipv4_peer_process_id(buffer);
            }

            return get_ipv6_peer_process_id(buffer);
        }
};

void cancel_timer(asio::steady_timer &timer) noexcept
{
    try
    {
        timer.cancel();
    }
    catch(...)
    {
    }
}

uint32_t get_socket_peer_process_id(uintptr_t socket)
{
    return ipc_socket_owner_query(socket).get_peer_process_id();
}