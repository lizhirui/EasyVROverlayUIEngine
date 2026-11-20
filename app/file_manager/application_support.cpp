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

namespace file_manager_support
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
    constexpr char32_t UNICODE_BMP_LAST = 0xffffu;
    constexpr char32_t UNICODE_SUPPLEMENTARY_FIRST = 0x10000u;
    constexpr char32_t UNICODE_SCALAR_LAST = 0x10ffffu;
    constexpr uint32_t UNICODE_SURROGATE_SHIFT = 10u;
    constexpr char32_t UNICODE_SURROGATE_PAYLOAD_MASK = 0x3ffu;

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

                FILE_MANAGER_REQUIRE(size <= (text.size() - offset), easyvrui::error_key_t::truncated_utf8);

                for(size_t index = 1u;index < size;index++)
                {
                    uint8_t continuation = static_cast<uint8_t>(text[offset + index]);
                    FILE_MANAGER_REQUIRE(static_cast<uint8_t>(continuation & UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION_PREFIX, easyvrui::error_key_t::invalid_utf8_continuation_byte);
                    scalar = static_cast<char32_t>((scalar << UTF8_CONTINUATION_BIT_COUNT) | static_cast<char32_t>(continuation & UTF8_CONTINUATION_PAYLOAD_MASK));
                }

                FILE_MANAGER_REQUIRE(scalar >= minimum, easyvrui::error_key_t::overlong_utf8);
                FILE_MANAGER_REQUIRE(is_valid_unicode_scalar(scalar), easyvrui::error_key_t::invalid_utf8_scalar);
            }

            result.push_back(scalar);
            offset += size;
        }

        return result;
    }

    string convert_u32str_to_str(const u32string &text)
    {
        string result;
        result.reserve(text.size());

        for(char32_t scalar : text)
        {
            FILE_MANAGER_REQUIRE(is_valid_unicode_scalar(scalar), easyvrui::error_key_t::invalid_utf32_scalar);

            if(scalar <= static_cast<char32_t>(UTF8_ASCII_LAST))
            {
                result.push_back(static_cast<char>(scalar));
            }
            else if(scalar < UTF8_THREE_BYTE_SCALAR_FIRST)
            {
                result.push_back(static_cast<char>(UTF8_TWO_BYTE_PREFIX | static_cast<uint8_t>(scalar >> 6u)));
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | static_cast<uint8_t>(scalar & UTF8_CONTINUATION_PAYLOAD_MASK)));
            }
            else if(scalar < UTF8_FOUR_BYTE_SCALAR_FIRST)
            {
                result.push_back(static_cast<char>(UTF8_THREE_BYTE_PREFIX | static_cast<uint8_t>(scalar >> 12u)));
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | static_cast<uint8_t>((scalar >> 6u) & UTF8_CONTINUATION_PAYLOAD_MASK)));
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | static_cast<uint8_t>(scalar & UTF8_CONTINUATION_PAYLOAD_MASK)));
            }
            else
            {
                result.push_back(static_cast<char>(UTF8_FOUR_BYTE_PREFIX | static_cast<uint8_t>(scalar >> 18u)));
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | static_cast<uint8_t>((scalar >> 12u) & UTF8_CONTINUATION_PAYLOAD_MASK)));
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | static_cast<uint8_t>((scalar >> 6u) & UTF8_CONTINUATION_PAYLOAD_MASK)));
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | static_cast<uint8_t>(scalar & UTF8_CONTINUATION_PAYLOAD_MASK)));
            }
        }

        return result;
    }

    wstring convert_u32str_to_wstr(const u32string &text)
    {
        wstring result;
        result.reserve(text.size());

        for(char32_t scalar : text)
        {
            FILE_MANAGER_REQUIRE(is_valid_unicode_scalar(scalar), easyvrui::error_key_t::invalid_utf32_scalar);

            if(scalar <= UNICODE_BMP_LAST)
            {
                result.push_back(static_cast<wchar_t>(scalar));
            }
            else
            {
                char32_t value = scalar - UNICODE_SUPPLEMENTARY_FIRST;
                char32_t high = UNICODE_HIGH_SURROGATE_FIRST + (value >> UNICODE_SURROGATE_SHIFT);
                char32_t low = UNICODE_LOW_SURROGATE_FIRST + (value & UNICODE_SURROGATE_PAYLOAD_MASK);
                result.push_back(static_cast<wchar_t>(high));
                result.push_back(static_cast<wchar_t>(low));
            }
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
                FILE_MANAGER_REQUIRE((index + size_t{1}) < text.size(), easyvrui::error_key_t::truncated_utf16_surrogate);
                char32_t low = static_cast<char32_t>(text[index + size_t{1}]);
                FILE_MANAGER_REQUIRE((low >= UNICODE_LOW_SURROGATE_FIRST) && (low <= UNICODE_LOW_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_surrogate);
                scalar = (UNICODE_SUPPLEMENTARY_FIRST + ((scalar - UNICODE_HIGH_SURROGATE_FIRST) << UNICODE_SURROGATE_SHIFT)) + (low - UNICODE_LOW_SURROGATE_FIRST);
                index++;
            }
            else
            {
                FILE_MANAGER_REQUIRE((scalar < UNICODE_LOW_SURROGATE_FIRST) || (scalar > UNICODE_LOW_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_low_surrogate);
            }

            result.push_back(scalar);
        }

        return result;
    }

    u32string format_text(const u32string &pattern, const vector<u32string> &argument_list)
    {
        static constexpr size_t DECIMAL_BASE = 10u;
        u32string result;
        result.reserve(pattern.size());
        size_t offset = 0u;

        while(offset < pattern.size())
        {
            if(pattern[offset] == U'{')
            {
                size_t cursor = offset + size_t{1u};
                size_t index = 0u;
                bool valid = true;

                while((cursor < pattern.size()) && ((pattern[cursor] >= U'0') && (pattern[cursor] <= U'9')))
                {
                    size_t digit = static_cast<size_t>(pattern[cursor] - U'0');

                    if(index > ((numeric_limits<size_t>::max() - digit) / DECIMAL_BASE))
                    {
                        valid = false;
                        break;
                    }

                    index = (index * DECIMAL_BASE) + digit;
                    cursor++;
                }

                if(((valid && (cursor > (offset + size_t{1u}))) && (cursor < pattern.size())) && ((pattern[cursor] == U'}') && (index < argument_list.size())))
                {
                    result += argument_list[index];
                    offset = cursor + size_t{1u};
                    continue;
                }
            }

            result += pattern[offset];
            offset++;
        }

        return result;
    }
}