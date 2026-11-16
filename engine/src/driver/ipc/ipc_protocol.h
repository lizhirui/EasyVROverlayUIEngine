#pragma once

#include "common/protocol_key.h"
#include <cstddef>
#include <cstdint>

inline constexpr uint32_t IPC_PROTOCOL_VERSION = 1u;
inline constexpr uint32_t IPC_AUTHENTICATION_TIMEOUT_MILLISECOND = 5000u;
inline constexpr uint32_t IPC_HEARTBEAT_INTERVAL_MILLISECOND = 1000u;
inline constexpr uint32_t IPC_HEARTBEAT_TIMEOUT_MILLISECOND = 10000u;
inline constexpr uint32_t IPC_PROCESS_CHECK_INTERVAL_MILLISECOND = 1000u;
inline constexpr size_t IPC_NONCE_BYTE_COUNT = 32u;
inline constexpr size_t IPC_SESSION_TOKEN_BYTE_COUNT = 32u;
inline constexpr char IPC_AUTHENTICATION_CONTEXT[] = "easyvrui-ipc-auth-v1";