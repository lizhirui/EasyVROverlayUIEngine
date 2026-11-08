#include "wire.h"
#include <array>
#include <cstddef>
#include <cstdint>

using namespace std;

namespace wire
{
    array<uint8_t, sizeof(uint64_t)> encode_frame_size(uint64_t size)
    {
        array<uint8_t, sizeof(uint64_t)> result{};

        for(size_t index = 0u;index < result.size();index++)
        {
            result[index] = static_cast<uint8_t>(size & FRAME_BYTE_MASK);
            size >>= BIT_COUNT_PER_FRAME_BYTE;
        }

        return result;
    }

    uint64_t decode_frame_size(const array<uint8_t, sizeof(uint64_t)> &value)
    {
        uint64_t result = 0u;

        for(auto byte_iterator = value.rbegin();byte_iterator != value.rend();byte_iterator++)
        {
            result = (result << BIT_COUNT_PER_FRAME_BYTE) | static_cast<uint64_t>(*byte_iterator);
        }

        return result;
    }
}