#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <optional>
#include <string>

namespace easyvrui
{
    class window;
    ENGINE_INTERFACE_API std::optional<uint32_t> color_dialog(uint32_t color = 0x000000ffu, const std::u32string &title = U"", uint32_t default_color = 0x000000ffu, window *owner = nullptr);
}