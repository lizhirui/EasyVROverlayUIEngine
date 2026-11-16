#pragma once

#include "engine_interface_api.h"
#include "common/value.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace easyvrui
{
    class window;
    ENGINE_INTERFACE_API void show_input_ui(window &item, const rectangle_t &rectangle, std::function<void(bool)> completion = {});
    ENGINE_INTERFACE_API void hide_input_ui(std::function<void(bool)> completion = {});
    ENGINE_INTERFACE_API void set_application_name(const std::u32string &application_name);
    ENGINE_INTERFACE_API void run(const std::u32string &application_name);
    ENGINE_INTERFACE_API bool pump(uint64_t timeout_millisecond = 0u);
    ENGINE_INTERFACE_API std::filesystem::path get_application_directory();
    ENGINE_INTERFACE_API std::string get_preferred_ui_language();
    ENGINE_INTERFACE_API double measure_text(const std::u32string &text, const font_t &font);
}