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

namespace form_designer_support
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
    constexpr char BASE64_ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    constexpr char BASE64_PADDING = '=';
    constexpr size_t BASE64_INPUT_GROUP_SIZE = 3u;
    constexpr size_t BASE64_OUTPUT_GROUP_SIZE = 4u;
    constexpr uint32_t BASE64_SEXTET_MASK = 0x3fu;
    constexpr uint32_t BASE64_SEXTET_BIT_COUNT = 6u;
    constexpr uint32_t BASE64_BYTE_BIT_COUNT = 8u;
    constexpr uint32_t BASE64_FIRST_SHIFT = 18u;
    constexpr uint32_t BASE64_SECOND_SHIFT = 12u;
    constexpr size_t BASE64_SEXTET_COUNT = 64u;
    constexpr uint32_t BASE64_SINGLE_PADDING_MASK = 0x03u;
    constexpr uint32_t BASE64_DOUBLE_PADDING_MASK = 0x0fu;
    constexpr uint8_t BASE64_INVALID_VALUE = 0xffu;

    static uint8_t decode_base64_character(char value)
    {
        static const array<uint8_t, static_cast<size_t>(numeric_limits<uint8_t>::max()) + size_t{1u}> VALUE_TABLE = []()
        {
            array<uint8_t, static_cast<size_t>(numeric_limits<uint8_t>::max()) + size_t{1u}> result{};
            result.fill(BASE64_INVALID_VALUE);

            for(size_t index = 0u;index < BASE64_SEXTET_COUNT;index++)
            {
                result[static_cast<uint8_t>(BASE64_ALPHABET[index])] = static_cast<uint8_t>(index);
            }

            return result;
        }();

        return VALUE_TABLE[static_cast<uint8_t>(value)];
    }

    size_t get_base64_encoded_size(size_t byte_count)
    {
        size_t group_count = (byte_count / BASE64_INPUT_GROUP_SIZE) + static_cast<size_t>((byte_count % BASE64_INPUT_GROUP_SIZE) != 0u);
        FORM_DESIGNER_REQUIRE(group_count <= (string{}.max_size() / BASE64_OUTPUT_GROUP_SIZE), easyvrui::error_key_t::base64_size_overflow);
        return group_count * BASE64_OUTPUT_GROUP_SIZE;
    }

    string encode_base64(span<const uint8_t> byte_buffer)
    {
        string result(get_base64_encoded_size(byte_buffer.size()), BASE64_PADDING);
        size_t output_offset = 0u;

        for(size_t offset = 0u;offset < byte_buffer.size();)
        {
            size_t remaining = byte_buffer.size() - offset;
            uint32_t first = byte_buffer[offset];
            uint32_t second = (remaining > size_t{1u}) ? static_cast<uint32_t>(byte_buffer[offset + size_t{1u}]) : uint32_t{0u};
            uint32_t third = (remaining > size_t{2u}) ? static_cast<uint32_t>(byte_buffer[offset + size_t{2u}]) : uint32_t{0u};
            uint32_t group = ((first << (BASE64_BYTE_BIT_COUNT * uint32_t{2u})) | (second << BASE64_BYTE_BIT_COUNT)) | third;
            result[output_offset] = BASE64_ALPHABET[((group >> BASE64_FIRST_SHIFT) & BASE64_SEXTET_MASK)];
            result[output_offset + size_t{1u}] = BASE64_ALPHABET[((group >> BASE64_SECOND_SHIFT) & BASE64_SEXTET_MASK)];

            if(remaining > size_t{1u})
            {
                result[output_offset + size_t{2u}] = BASE64_ALPHABET[((group >> BASE64_SEXTET_BIT_COUNT) & BASE64_SEXTET_MASK)];
            }

            if(remaining > size_t{2u})
            {
                result[output_offset + size_t{3u}] = BASE64_ALPHABET[(group & BASE64_SEXTET_MASK)];
            }

            offset += min(remaining, BASE64_INPUT_GROUP_SIZE);
            output_offset += BASE64_OUTPUT_GROUP_SIZE;
        }

        return result;
    }

    vector<uint8_t> decode_base64(string_view text)
    {
        FORM_DESIGNER_REQUIRE((text.size() % BASE64_OUTPUT_GROUP_SIZE) == 0u, easyvrui::error_key_t::invalid_base64);

        if(text.empty())
        {
            return {};
        }

        size_t padding_count = static_cast<size_t>(text.back() == BASE64_PADDING) + static_cast<size_t>(text[text.size() - size_t{2u}] == BASE64_PADDING);
        size_t decoded_size = ((text.size() / BASE64_OUTPUT_GROUP_SIZE) * BASE64_INPUT_GROUP_SIZE) - padding_count;
        vector<uint8_t> result;
        FORM_DESIGNER_REQUIRE(decoded_size <= result.max_size(), easyvrui::error_key_t::base64_size_overflow);
        result.reserve(decoded_size);

        for(size_t offset = 0u;offset < text.size();offset += BASE64_OUTPUT_GROUP_SIZE)
        {
            bool last_group = (text.size() - offset) == BASE64_OUTPUT_GROUP_SIZE;
            uint8_t first = decode_base64_character(text[offset]);
            uint8_t second = decode_base64_character(text[offset + size_t{1u}]);
            char third_character = text[offset + size_t{2u}];
            char fourth_character = text[offset + size_t{3u}];
            bool third_padding = third_character == BASE64_PADDING;
            bool fourth_padding = fourth_character == BASE64_PADDING;
            FORM_DESIGNER_REQUIRE((first != BASE64_INVALID_VALUE) && (second != BASE64_INVALID_VALUE), easyvrui::error_key_t::invalid_base64);
            FORM_DESIGNER_REQUIRE((!third_padding || fourth_padding) && ((!third_padding && !fourth_padding) || last_group), easyvrui::error_key_t::invalid_base64);
            uint8_t third = third_padding ? uint8_t{0u} : decode_base64_character(third_character);
            uint8_t fourth = fourth_padding ? uint8_t{0u} : decode_base64_character(fourth_character);
            FORM_DESIGNER_REQUIRE((third != BASE64_INVALID_VALUE) && (fourth != BASE64_INVALID_VALUE), easyvrui::error_key_t::invalid_base64);
            FORM_DESIGNER_REQUIRE(!third_padding || ((static_cast<uint32_t>(second) & BASE64_DOUBLE_PADDING_MASK) == 0u), easyvrui::error_key_t::invalid_base64);
            FORM_DESIGNER_REQUIRE((third_padding || !fourth_padding) || ((static_cast<uint32_t>(third) & BASE64_SINGLE_PADDING_MASK) == 0u), easyvrui::error_key_t::invalid_base64);
            uint32_t group = ((static_cast<uint32_t>(first) << BASE64_FIRST_SHIFT) | (static_cast<uint32_t>(second) << BASE64_SECOND_SHIFT)) | ((static_cast<uint32_t>(third) << BASE64_SEXTET_BIT_COUNT) | static_cast<uint32_t>(fourth));
            result.push_back(static_cast<uint8_t>(group >> (BASE64_BYTE_BIT_COUNT * uint32_t{2u})));

            if(!third_padding)
            {
                result.push_back(static_cast<uint8_t>(group >> BASE64_BYTE_BIT_COUNT));
            }

            if(!fourth_padding)
            {
                result.push_back(static_cast<uint8_t>(group));
            }
        }

        return result;
    }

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

                FORM_DESIGNER_REQUIRE(size <= (text.size() - offset), easyvrui::error_key_t::truncated_utf8);

                for(size_t index = 1u;index < size;index++)
                {
                    uint8_t continuation = static_cast<uint8_t>(text[offset + index]);
                    FORM_DESIGNER_REQUIRE(static_cast<uint8_t>(continuation & UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION_PREFIX, easyvrui::error_key_t::invalid_utf8_continuation_byte);
                    scalar = static_cast<char32_t>((scalar << UTF8_CONTINUATION_BIT_COUNT) | static_cast<char32_t>(continuation & UTF8_CONTINUATION_PAYLOAD_MASK));
                }

                FORM_DESIGNER_REQUIRE(scalar >= minimum, easyvrui::error_key_t::overlong_utf8);
                FORM_DESIGNER_REQUIRE(is_valid_unicode_scalar(scalar), easyvrui::error_key_t::invalid_utf8_scalar);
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
            FORM_DESIGNER_REQUIRE(is_valid_unicode_scalar(scalar), easyvrui::error_key_t::invalid_utf32_scalar);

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

    u32string convert_wstr_to_u32str(const wstring &text)
    {
        u32string result;
        result.reserve(text.size());

        for(size_t index = 0u;index < text.size();index++)
        {
            char32_t scalar = static_cast<char32_t>(text[index]);

            if((scalar >= UNICODE_HIGH_SURROGATE_FIRST) && (scalar <= UNICODE_HIGH_SURROGATE_LAST))
            {
                FORM_DESIGNER_REQUIRE((index + size_t{1}) < text.size(), easyvrui::error_key_t::truncated_utf16_surrogate);
                char32_t low = static_cast<char32_t>(text[index + size_t{1}]);
                FORM_DESIGNER_REQUIRE((low >= UNICODE_LOW_SURROGATE_FIRST) && (low <= UNICODE_LOW_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_surrogate);
                scalar = (UNICODE_SUPPLEMENTARY_FIRST + ((scalar - UNICODE_HIGH_SURROGATE_FIRST) << UNICODE_SURROGATE_SHIFT)) + (low - UNICODE_LOW_SURROGATE_FIRST);
                index++;
            }
            else
            {
                FORM_DESIGNER_REQUIRE((scalar < UNICODE_LOW_SURROGATE_FIRST) || (scalar > UNICODE_LOW_SURROGATE_LAST), easyvrui::error_key_t::invalid_utf16_low_surrogate);
            }

            result.push_back(scalar);
        }

        return result;
    }
}