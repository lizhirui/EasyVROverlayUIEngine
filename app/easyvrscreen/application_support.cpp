#include "application_support.h"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>

using namespace std;

namespace screen_support
{
    constexpr uint8_t UTF8_ASCII_LAST = 0x7fu;
    constexpr uint32_t UTF8_CONTINUATION_BIT_COUNT = 6u;
    constexpr char32_t UTF8_CONTINUATION_MASK = 0xc0u;
    constexpr char32_t UTF8_CONTINUATION_PREFIX = 0x80u;
    constexpr char32_t UTF8_CONTINUATION_PAYLOAD_MASK = 0x3fu;
    constexpr char32_t UTF8_TWO_BYTE_MASK = 0xe0u;
    constexpr char32_t UTF8_TWO_BYTE_PREFIX = 0xc0u;
    constexpr char32_t UTF8_TWO_BYTE_PAYLOAD_MASK = 0x1fu;
    constexpr char32_t UTF8_THREE_BYTE_MASK = 0xf0u;
    constexpr char32_t UTF8_THREE_BYTE_PREFIX = 0xe0u;
    constexpr char32_t UTF8_THREE_BYTE_PAYLOAD_MASK = 0x0fu;
    constexpr char32_t UTF8_FOUR_BYTE_MASK = 0xf8u;
    constexpr char32_t UTF8_FOUR_BYTE_PREFIX = 0xf0u;
    constexpr char32_t UTF8_FOUR_BYTE_PAYLOAD_MASK = 0x07u;
    constexpr char32_t UTF8_TWO_BYTE_SCALAR_FIRST = 0x80u;
    constexpr char32_t UTF8_THREE_BYTE_SCALAR_FIRST = 0x800u;
    constexpr char32_t UNICODE_HIGH_SURROGATE_FIRST = 0xd800u;
    constexpr char32_t UNICODE_LOW_SURROGATE_FIRST = 0xdc00u;
    constexpr char32_t UNICODE_SURROGATE_LAST = 0xdfffu;
    constexpr char32_t UNICODE_SUPPLEMENTARY_FIRST = 0x10000u;
    constexpr char32_t UNICODE_SCALAR_LAST = 0x10ffffu;
    constexpr uint32_t UNICODE_SURROGATE_SHIFT = 10u;
    constexpr char32_t UNICODE_SURROGATE_PAYLOAD_MASK = 0x3ffu;

    u32string convert_str_to_u32str(const string &text)
    {
        u32string result;
        result.reserve(text.size());
        size_t offset = 0u;

        while(offset < text.size())
        {
            char32_t first = static_cast<uint8_t>(text[offset]);
            size_t size = 1u;
            char32_t scalar = first;
            char32_t minimum = 0u;

            if(first > static_cast<char32_t>(UTF8_ASCII_LAST))
            {
                if((first & UTF8_TWO_BYTE_MASK) == UTF8_TWO_BYTE_PREFIX)
                {
                    size = 2u;
                    scalar = first & UTF8_TWO_BYTE_PAYLOAD_MASK;
                    minimum = UTF8_TWO_BYTE_SCALAR_FIRST;
                }
                else if((first & UTF8_THREE_BYTE_MASK) == UTF8_THREE_BYTE_PREFIX)
                {
                    size = 3u;
                    scalar = first & UTF8_THREE_BYTE_PAYLOAD_MASK;
                    minimum = UTF8_THREE_BYTE_SCALAR_FIRST;
                }
                else
                {
                    EASYVRSCREEN_REQUIRE((first & UTF8_FOUR_BYTE_MASK) == UTF8_FOUR_BYTE_PREFIX, easyvrui::error_key_t::invalid_utf8_leading_byte);
                    size = 4u;
                    scalar = first & UTF8_FOUR_BYTE_PAYLOAD_MASK;
                    minimum = UNICODE_SUPPLEMENTARY_FIRST;
                }

                EASYVRSCREEN_REQUIRE(size <= (text.size() - offset), easyvrui::error_key_t::truncated_utf8);

                for(size_t index = 1u;index < size;index++)
                {
                    char32_t code_unit = static_cast<uint8_t>(text[offset + index]);
                    EASYVRSCREEN_REQUIRE((code_unit & UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION_PREFIX, easyvrui::error_key_t::invalid_utf8_continuation_byte);
                    scalar = (scalar << UTF8_CONTINUATION_BIT_COUNT) | (code_unit & UTF8_CONTINUATION_PAYLOAD_MASK);
                }

                EASYVRSCREEN_REQUIRE(scalar >= minimum, easyvrui::error_key_t::overlong_utf8);
                EASYVRSCREEN_REQUIRE((scalar <= UNICODE_SCALAR_LAST) && ((scalar < UNICODE_HIGH_SURROGATE_FIRST) || (scalar > UNICODE_SURROGATE_LAST)), easyvrui::error_key_t::invalid_utf8_scalar);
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
            EASYVRSCREEN_REQUIRE((scalar <= UNICODE_SCALAR_LAST) && ((scalar < UNICODE_HIGH_SURROGATE_FIRST) || (scalar > UNICODE_SURROGATE_LAST)), easyvrui::error_key_t::invalid_utf32_scalar);

            if(scalar < UTF8_TWO_BYTE_SCALAR_FIRST)
            {
                result.push_back(static_cast<char>(scalar));
                continue;
            }

            uint32_t continuation_count = 1u;
            char32_t prefix = UTF8_TWO_BYTE_PREFIX;

            if(scalar >= UNICODE_SUPPLEMENTARY_FIRST)
            {
                continuation_count = 3u;
                prefix = UTF8_FOUR_BYTE_PREFIX;
            }
            else if(scalar >= UTF8_THREE_BYTE_SCALAR_FIRST)
            {
                continuation_count = 2u;
                prefix = UTF8_THREE_BYTE_PREFIX;
            }

            uint32_t shift = continuation_count * UTF8_CONTINUATION_BIT_COUNT;
            result.push_back(static_cast<char>(prefix | (scalar >> shift)));

            while(shift != 0u)
            {
                shift -= UTF8_CONTINUATION_BIT_COUNT;
                result.push_back(static_cast<char>(UTF8_CONTINUATION_PREFIX | ((scalar >> shift) & UTF8_CONTINUATION_PAYLOAD_MASK)));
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
            EASYVRSCREEN_REQUIRE((scalar <= UNICODE_SCALAR_LAST) && ((scalar < UNICODE_HIGH_SURROGATE_FIRST) || (scalar > UNICODE_SURROGATE_LAST)), easyvrui::error_key_t::invalid_utf32_scalar);

            if(scalar < UNICODE_SUPPLEMENTARY_FIRST)
            {
                result.push_back(static_cast<wchar_t>(scalar));
            }
            else
            {
                char32_t value = scalar - UNICODE_SUPPLEMENTARY_FIRST;
                result.push_back(static_cast<wchar_t>(UNICODE_HIGH_SURROGATE_FIRST + (value >> UNICODE_SURROGATE_SHIFT)));
                result.push_back(static_cast<wchar_t>(UNICODE_LOW_SURROGATE_FIRST + (value & UNICODE_SURROGATE_PAYLOAD_MASK)));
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

            if((scalar >= UNICODE_HIGH_SURROGATE_FIRST) && (scalar < UNICODE_LOW_SURROGATE_FIRST))
            {
                index++;
                EASYVRSCREEN_REQUIRE(index < text.size(), easyvrui::error_key_t::truncated_utf16_surrogate);
                char32_t low = static_cast<char32_t>(text[index]);
                EASYVRSCREEN_REQUIRE((low >= UNICODE_LOW_SURROGATE_FIRST) && (low <= UNICODE_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_surrogate);
                scalar = (UNICODE_SUPPLEMENTARY_FIRST + ((scalar - UNICODE_HIGH_SURROGATE_FIRST) << UNICODE_SURROGATE_SHIFT)) + (low - UNICODE_LOW_SURROGATE_FIRST);
            }
            else
            {
                EASYVRSCREEN_REQUIRE((scalar < UNICODE_LOW_SURROGATE_FIRST) || (scalar > UNICODE_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_low_surrogate);
            }

            result.push_back(scalar);
        }

        return result;
    }

    filesystem::path get_local_app_data_directory()
    {
        wchar_t *value = nullptr;
        auto status = _wdupenv_s(&value, nullptr, L"LOCALAPPDATA");
        unique_ptr<wchar_t, decltype(&free)> buffer(value, free);
        return ((status == 0) && buffer) ? filesystem::path(buffer.get()) : filesystem::path{};
    }
}