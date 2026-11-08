#pragma once

#include "engine_interface_api.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace wire
{
    using std::array;
    static constexpr uint64_t FRAME_BYTE_MASK = 0xffu;
    static constexpr size_t BIT_COUNT_PER_FRAME_BYTE = 8u;
    ENGINE_INTERFACE_API array<uint8_t, sizeof(uint64_t)> encode_frame_size(uint64_t size);
    ENGINE_INTERFACE_API uint64_t decode_frame_size(const array<uint8_t, sizeof(uint64_t)> &value);
    ENGINE_INTERFACE_API void initialize();
}