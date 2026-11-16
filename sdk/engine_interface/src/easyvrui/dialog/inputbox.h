#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <optional>
#include <string>

namespace easyvrui
{
    class window;
    ENGINE_INTERFACE_API std::optional<std::u32string> inputbox(const std::u32string &prompt, const std::u32string &title = U"", const std::u32string &initial_text = U"", window *owner = nullptr, uint64_t max_length = 0u);
}