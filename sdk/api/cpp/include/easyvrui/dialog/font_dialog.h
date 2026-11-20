#pragma once

#include "engine_interface_api.h"
#include "common/value.h"
#include <optional>
#include <string>

namespace easyvrui
{
    class window;
    ENGINE_INTERFACE_API std::optional<font_t> font_dialog(const font_t &font = font_t{}, const std::u32string &title = U"", const font_t &default_font = font_t{}, window *owner = nullptr);
}