#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace easyvrui
{
    using std::string;
    using std::u32string;
    using std::wstring;
    bool is_valid_unicode_scalar(char32_t value);
    size_t get_base64_encoded_size(size_t byte_count);
    string encode_base64(std::span<const uint8_t> byte_buffer);
    std::vector<uint8_t> decode_base64(std::string_view text);
    string convert_byte_buffer_to_hex(const uint8_t *data, size_t size);
    u32string convert_str_to_u32str(const string &text);
    string convert_u32str_to_str(const u32string &text);
    wstring convert_u32str_to_wstr(const u32string &text);
    u32string convert_wstr_to_u32str(const wstring &text);
    std::u32string format_text(const std::u32string &pattern, const std::vector<std::u32string> &argument_list);
}