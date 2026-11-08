#pragma once

#include <optional>
#include <string>

using std::optional;
using std::u32string;
optional<u32string> read_clipboard();
bool write_clipboard(const u32string &text);