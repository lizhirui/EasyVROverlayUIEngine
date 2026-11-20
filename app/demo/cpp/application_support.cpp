#include "application_support.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace std;

namespace demo_support
{
    constexpr uint8_t UTF8_ASCII_LAST = 0x7fu;
    constexpr uint8_t UTF8_CONTINUATION_MASK = 0xc0u;
    constexpr uint8_t UTF8_CONTINUATION_PREFIX = 0x80u;
    constexpr uint8_t UTF8_CONTINUATION_PAYLOAD_MASK = 0x3fu;
    constexpr uint8_t UTF8_TWO_BYTE_MASK = 0xe0u;
    constexpr uint8_t UTF8_TWO_BYTE_PREFIX = 0xc0u;
    constexpr uint8_t UTF8_TWO_BYTE_PAYLOAD_MASK = 0x1fu;
    constexpr uint8_t UTF8_THREE_BYTE_MASK = 0xf0u;
    constexpr uint8_t UTF8_THREE_BYTE_PREFIX = 0xe0u;
    constexpr uint8_t UTF8_THREE_BYTE_PAYLOAD_MASK = 0x0fu;
    constexpr uint8_t UTF8_FOUR_BYTE_MASK = 0xf8u;
    constexpr uint8_t UTF8_FOUR_BYTE_PREFIX = 0xf0u;
    constexpr uint8_t UTF8_FOUR_BYTE_PAYLOAD_MASK = 0x07u;
    constexpr uint32_t UTF8_CONTINUATION_BIT_COUNT = 6u;
    constexpr char32_t UTF8_TWO_BYTE_SCALAR_FIRST = 0x80u;
    constexpr char32_t UTF8_THREE_BYTE_SCALAR_FIRST = 0x800u;
    constexpr char32_t UTF8_FOUR_BYTE_SCALAR_FIRST = 0x10000u;
    constexpr char32_t UNICODE_SURROGATE_FIRST = 0xd800u;
    constexpr char32_t UNICODE_SURROGATE_LAST = 0xdfffu;
    constexpr char32_t UNICODE_HIGH_SURROGATE_FIRST = 0xd800u;
    constexpr char32_t UNICODE_HIGH_SURROGATE_LAST = 0xdbffu;
    constexpr char32_t UNICODE_LOW_SURROGATE_FIRST = 0xdc00u;
    constexpr char32_t UNICODE_LOW_SURROGATE_LAST = 0xdfffu;
    constexpr char32_t UNICODE_SUPPLEMENTARY_FIRST = 0x10000u;
    constexpr char32_t UNICODE_SCALAR_LAST = 0x10ffffu;
    constexpr uint32_t UNICODE_SURROGATE_SHIFT = 10u;

    bool is_valid_unicode_scalar(char32_t value)
    {
        return (value <= UNICODE_SCALAR_LAST) && ((value < UNICODE_SURROGATE_FIRST) || (value > UNICODE_SURROGATE_LAST));
    }

    u32string convert_str_to_u32str(const string &text)
    {
        u32string result;
        result.reserve(text.size());
        size_t offset = 0u;

        while(offset < text.size())
        {
            uint8_t first = static_cast<uint8_t>(text[offset]);
            size_t size = 1u;
            char32_t scalar = static_cast<char32_t>(first);
            char32_t minimum = char32_t{};

            if(first > UTF8_ASCII_LAST)
            {
                if(static_cast<uint8_t>(first & UTF8_TWO_BYTE_MASK) == UTF8_TWO_BYTE_PREFIX)
                {
                    size = 2u;
                    scalar = static_cast<char32_t>(first & UTF8_TWO_BYTE_PAYLOAD_MASK);
                    minimum = UTF8_TWO_BYTE_SCALAR_FIRST;
                }
                else if(static_cast<uint8_t>(first & UTF8_THREE_BYTE_MASK) == UTF8_THREE_BYTE_PREFIX)
                {
                    size = 3u;
                    scalar = static_cast<char32_t>(first & UTF8_THREE_BYTE_PAYLOAD_MASK);
                    minimum = UTF8_THREE_BYTE_SCALAR_FIRST;
                }
                else if(static_cast<uint8_t>(first & UTF8_FOUR_BYTE_MASK) == UTF8_FOUR_BYTE_PREFIX)
                {
                    size = 4u;
                    scalar = static_cast<char32_t>(first & UTF8_FOUR_BYTE_PAYLOAD_MASK);
                    minimum = UTF8_FOUR_BYTE_SCALAR_FIRST;
                }
                else
                {
                    throw easyvrui::engine_error(easyvrui::error_key_t::invalid_utf8_leading_byte);
                }

                DEMO_REQUIRE(size <= (text.size() - offset), easyvrui::error_key_t::truncated_utf8);

                for(size_t index = 1u;index < size;index++)
                {
                    uint8_t continuation = static_cast<uint8_t>(text[offset + index]);
                    DEMO_REQUIRE(static_cast<uint8_t>(continuation & UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION_PREFIX, easyvrui::error_key_t::invalid_utf8_continuation_byte);
                    scalar = static_cast<char32_t>((scalar << UTF8_CONTINUATION_BIT_COUNT) | static_cast<char32_t>(continuation & UTF8_CONTINUATION_PAYLOAD_MASK));
                }

                DEMO_REQUIRE(scalar >= minimum, easyvrui::error_key_t::overlong_utf8);
                DEMO_REQUIRE(is_valid_unicode_scalar(scalar), easyvrui::error_key_t::invalid_utf8_scalar);
            }

            result.push_back(scalar);
            offset += size;
        }

        return result;
    }

    u32string convert_wstr_to_u32str(const wstring &text)
    {
        u32string result;
        result.reserve(text.size());

        for(size_t index = 0u;index < text.size();index++)
        {
            char32_t scalar = static_cast<char32_t>(text[index]);

            if((scalar >= UNICODE_HIGH_SURROGATE_FIRST) && (scalar <= UNICODE_HIGH_SURROGATE_LAST))
            {
                DEMO_REQUIRE((index + size_t{1}) < text.size(), easyvrui::error_key_t::truncated_utf16_surrogate);
                char32_t low = static_cast<char32_t>(text[index + size_t{1}]);
                DEMO_REQUIRE((low >= UNICODE_LOW_SURROGATE_FIRST) && (low <= UNICODE_LOW_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_surrogate);
                scalar = (UNICODE_SUPPLEMENTARY_FIRST + ((scalar - UNICODE_HIGH_SURROGATE_FIRST) << UNICODE_SURROGATE_SHIFT)) + (low - UNICODE_LOW_SURROGATE_FIRST);
                index++;
            }
            else
            {
                DEMO_REQUIRE((scalar < UNICODE_LOW_SURROGATE_FIRST) || (scalar > UNICODE_LOW_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_low_surrogate);
            }

            result.push_back(scalar);
        }

        return result;
    }
}