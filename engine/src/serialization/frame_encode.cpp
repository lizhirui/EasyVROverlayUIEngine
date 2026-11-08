#include "frame_encode.h"
#include <cstddef>
#include <cstdint>

using namespace std;

constexpr uint64_t FRAME_BYTE_MASK = 0xffu;
constexpr uint64_t FRAME_BYTE_BIT_COUNT = 8u;

frame_header_t encode_frame_size(uint64_t size)
{
    frame_header_t result{};

    for(size_t index = 0u;index < result.size();index++)
    {
        result[index] = static_cast<uint8_t>(size & FRAME_BYTE_MASK);
        size >>= FRAME_BYTE_BIT_COUNT;
    }

    return result;
}

uint64_t decode_frame_size(const frame_header_t &value)
{
    uint64_t result = 0u;

    for(auto byte_iterator = value.rbegin();byte_iterator != value.rend();byte_iterator++)
    {
        result = (result << FRAME_BYTE_BIT_COUNT) | static_cast<uint64_t>(*byte_iterator);
    }

    return result;
}