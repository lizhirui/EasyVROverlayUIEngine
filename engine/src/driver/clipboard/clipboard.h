#pragma once

#include <optional>
#include <string>
#include <cstdint>
#include <vector>

struct clipboard_image_data_t
{
    std::vector<uint8_t> dib_v5;
    std::vector<uint8_t> dib;
    std::vector<uint8_t> png;
};

using std::optional;
using std::u32string;
optional<u32string> read_clipboard();
bool write_clipboard(const u32string &text);
bool write_clipboard_image(const clipboard_image_data_t &image);