#pragma once

#include <optional>
#include <string>
#include <cstdint>
#include <span>

using std::optional;
using std::u32string;
optional<u32string> read_clipboard();
bool write_clipboard(const u32string &text);
bool write_clipboard_image(std::span<const uint8_t> dib_data);