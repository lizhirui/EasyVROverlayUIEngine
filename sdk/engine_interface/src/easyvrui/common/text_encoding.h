#pragma once

#include "engine_interface_api.h"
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
    ENGINE_INTERFACE_API bool is_valid_unicode_scalar(char32_t value);
    ENGINE_INTERFACE_API size_t get_base64_encoded_size(size_t byte_count);
    ENGINE_INTERFACE_API string encode_base64(std::span<const uint8_t> byte_buffer);
    ENGINE_INTERFACE_API std::vector<uint8_t> decode_base64(std::string_view text);
    ENGINE_INTERFACE_API string convert_byte_buffer_to_hex(const uint8_t *data, size_t size);
    ENGINE_INTERFACE_API u32string convert_str_to_u32str(const string &text);
    ENGINE_INTERFACE_API string convert_u32str_to_str(const u32string &text);
    ENGINE_INTERFACE_API wstring convert_u32str_to_wstr(const u32string &text);
    ENGINE_INTERFACE_API u32string convert_wstr_to_u32str(const wstring &text);
    ENGINE_INTERFACE_API std::u32string format_text(const std::u32string &pattern, const std::vector<std::u32string> &argument_list);
}