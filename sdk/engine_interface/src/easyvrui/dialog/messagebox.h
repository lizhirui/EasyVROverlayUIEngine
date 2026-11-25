#pragma once

#include "engine_interface_api.h"
#include "dialog/dialog_result.h"
#include <cstdint>
#include <string>
#include <vector>

namespace easyvrui
{
    class window;

    enum class messagebox_icon_t : uint32_t
    {
        none = 0u,
        error = 0x10u,
        question = 0x20u,
        warning = 0x30u,
        information = 0x40u
    };

    enum class messagebox_button_set_t : uint32_t
    {
        ok = 0u,
        ok_cancel = 1u,
        abort_retry_ignore = 2u,
        yes_no_cancel = 3u,
        yes_no = 4u,
        retry_cancel = 5u
    };

    struct messagebox_button_t
    {
        std::u32string name;
        std::u32string text;
    };

    ENGINE_INTERFACE_API dialog_result_t messagebox(const std::u32string &message, const std::u32string &title = U"", messagebox_button_set_t button_set = messagebox_button_set_t::ok, messagebox_icon_t icon = messagebox_icon_t::none, dialog_result_t default_button = dialog_result_t::none, window *owner = nullptr);
    ENGINE_INTERFACE_API void show_messagebox(const std::u32string &message, const std::u32string &title, messagebox_icon_t icon, window &owner);
    ENGINE_INTERFACE_API std::u32string messagebox(const std::u32string &message, const std::u32string &title, const std::vector<messagebox_button_t> &button_list, messagebox_icon_t icon = messagebox_icon_t::none, const std::u32string &default_button_name = U"", window *owner = nullptr);
}