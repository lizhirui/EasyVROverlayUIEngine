#pragma once

#include "engine_interface_api.h"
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

    enum class messagebox_result_t : uint32_t
    {
        none = 0u,
        ok = 1u,
        cancel = 2u,
        abort = 3u,
        retry = 4u,
        ignore = 5u,
        yes = 6u,
        no = 7u
    };

    struct messagebox_button_t
    {
        std::u32string name;
        std::u32string text;
    };

    ENGINE_INTERFACE_API messagebox_result_t messagebox(const std::u32string &message, const std::u32string &title = U"", messagebox_button_set_t button_set = messagebox_button_set_t::ok, messagebox_result_t default_button = messagebox_result_t::none, window *owner = nullptr, messagebox_icon_t icon = messagebox_icon_t::information);
    ENGINE_INTERFACE_API std::u32string messagebox(const std::u32string &message, const std::u32string &title, const std::vector<messagebox_button_t> &button_list, const std::u32string &default_button_name = U"", window *owner = nullptr, messagebox_icon_t icon = messagebox_icon_t::information);
}