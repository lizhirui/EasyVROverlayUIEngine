#include "color.h"
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <array>
#include <string>

namespace easyvrui
{
    using namespace std;

    color_t::color_t(uint32_t value) : value(value)
    {
    }

    array<uint8_t, 4u> color_t::get_rgba() const
    {
        static constexpr uint32_t CHANNEL_MASK = 0xffu;
        static constexpr uint32_t RED_SHIFT = 24u;
        static constexpr uint32_t GREEN_SHIFT = 16u;
        static constexpr uint32_t BLUE_SHIFT = 8u;
        return {static_cast<uint8_t>((value >> RED_SHIFT) & CHANNEL_MASK), static_cast<uint8_t>((value >> GREEN_SHIFT) & CHANNEL_MASK), static_cast<uint8_t>((value >> BLUE_SHIFT) & CHANNEL_MASK), static_cast<uint8_t>(value & CHANNEL_MASK)};
    }

    string color_t::get_hex() const
    {
        static constexpr int32_t CHANNEL_HEX_DIGIT_COUNT = 8;
        ostringstream output;
        (((((output << "0x") << uppercase) << hex) << setfill('0')) << setw(CHANNEL_HEX_DIGIT_COUNT)) << value;
        return output.str();
    }

    color_t color_t::create_with_alpha(uint8_t alpha) const
    {
        static constexpr uint32_t RGB_MASK = 0xffffff00u;
        return color_t{(value & RGB_MASK) | static_cast<uint32_t>(alpha)};
    }
}