#pragma once

#include <asio/steady_timer.hpp>
#include <cstdint>

void cancel_timer(asio::steady_timer &timer) noexcept;
uint32_t get_socket_peer_process_id(uintptr_t socket);