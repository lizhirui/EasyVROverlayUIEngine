#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <optional>
#include <string>

namespace easyvrui
{
    class window;
    ENGINE_INTERFACE_API std::optional<uint32_t> color_dialog(uint32_t color, const std::u32string &title = U"", window *owner = nullptr, std::optional<uint32_t> default_color = std::nullopt);
}