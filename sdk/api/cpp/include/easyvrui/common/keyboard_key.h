#pragma once

#include "engine_interface_api.h"
#include <string_view>

namespace easyvrui
{
    struct keyboard_modifier_t
    {
        bool ctrl = false;
        bool shift = false;
        bool alt = false;
        bool meta = false;
    };

    enum class keyboard_key_t
    {
        unknown,
        backquote,
        backspace,
        tab,
        enter,
        control,
        left_control,
        right_control,
        shift,
        left_shift,
        right_shift,
        alt,
        left_alt,
        right_alt,
        meta,
        left_meta,
        right_meta,
        pause,
        escape,
        space,
        left,
        right,
        up,
        down,
        home,
        end,
        page_up,
        page_down,
        insert,
        delete_key,
        caps_lock,
        num_lock,
        scroll_lock,
        menu,
        f1,
        f2,
        f3,
        f4,
        f5,
        f6,
        f7,
        f8,
        f9,
        f10,
        f11,
        f12,
        f13,
        f14,
        f15,
        f16,
        f17,
        f18,
        f19,
        f20,
        f21,
        f22,
        f23,
        f24
    };

    ENGINE_INTERFACE_API keyboard_key_t parse_keyboard_key(std::string_view text);
    ENGINE_INTERFACE_API keyboard_key_t parse_keyboard_key(std::u32string_view text);
}