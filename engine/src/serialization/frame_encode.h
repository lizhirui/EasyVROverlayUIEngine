#pragma once

#include <array>
#include <cstdint>

using std::array;
using frame_header_t = array<uint8_t, sizeof(uint64_t)>;
frame_header_t encode_frame_size(uint64_t size);
uint64_t decode_frame_size(const frame_header_t &value);