#pragma once

#include "engine_interface_api.h"
#include "common/value.h"
#include <functional>

namespace easyvr
{
    class window;
    ENGINE_INTERFACE_API void show_input_ui(window &item, const rectangle_t &rectangle, std::function<void(const json &)> completion = {});
    ENGINE_INTERFACE_API void hide_input_ui(std::function<void(const json &)> completion = {});
    ENGINE_INTERFACE_API void run();
    ENGINE_INTERFACE_API void pump();
}