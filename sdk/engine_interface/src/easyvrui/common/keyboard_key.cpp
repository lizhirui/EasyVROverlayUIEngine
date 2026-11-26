#include "keyboard_key.h"
#include <array>
#include <string_view>
#include <type_traits>
#include <unordered_map>

using namespace std;

namespace easyvrui
{
    struct keyboard_key_entry_t
    {
        string_view text;
        u32string_view u32text;
        keyboard_key_t key;
    };

    constexpr array KEY_ENTRY_LIST{keyboard_key_entry_t{"`", U"`", keyboard_key_t::backquote}, keyboard_key_entry_t{"Backquote", U"Backquote", keyboard_key_t::backquote}, keyboard_key_entry_t{"vk_192", U"vk_192", keyboard_key_t::backquote}, keyboard_key_entry_t{"Backspace", U"Backspace", keyboard_key_t::backspace}, keyboard_key_entry_t{"Tab", U"Tab", keyboard_key_t::tab}, keyboard_key_entry_t{"Enter", U"Enter", keyboard_key_t::enter}, keyboard_key_entry_t{"Return", U"Return", keyboard_key_t::enter}, keyboard_key_entry_t{"Ctrl", U"Ctrl", keyboard_key_t::control}, keyboard_key_entry_t{"Control", U"Control", keyboard_key_t::control}, keyboard_key_entry_t{"LeftCtrl", U"LeftCtrl", keyboard_key_t::left_control}, keyboard_key_entry_t{"LeftControl", U"LeftControl", keyboard_key_t::left_control}, keyboard_key_entry_t{"RightCtrl", U"RightCtrl", keyboard_key_t::right_control}, keyboard_key_entry_t{"RightControl", U"RightControl", keyboard_key_t::right_control}, keyboard_key_entry_t{"Shift", U"Shift", keyboard_key_t::shift}, keyboard_key_entry_t{"LeftShift", U"LeftShift", keyboard_key_t::left_shift}, keyboard_key_entry_t{"RightShift", U"RightShift", keyboard_key_t::right_shift}, keyboard_key_entry_t{"Alt", U"Alt", keyboard_key_t::alt}, keyboard_key_entry_t{"LeftAlt", U"LeftAlt", keyboard_key_t::left_alt}, keyboard_key_entry_t{"RightAlt", U"RightAlt", keyboard_key_t::right_alt}, keyboard_key_entry_t{"Meta", U"Meta", keyboard_key_t::meta}, keyboard_key_entry_t{"Win", U"Win", keyboard_key_t::meta}, keyboard_key_entry_t{"LeftMeta", U"LeftMeta", keyboard_key_t::left_meta}, keyboard_key_entry_t{"LeftWin", U"LeftWin", keyboard_key_t::left_meta}, keyboard_key_entry_t{"RightMeta", U"RightMeta", keyboard_key_t::right_meta}, keyboard_key_entry_t{"RightWin", U"RightWin", keyboard_key_t::right_meta}, keyboard_key_entry_t{"Pause", U"Pause", keyboard_key_t::pause}, keyboard_key_entry_t{"Escape", U"Escape", keyboard_key_t::escape}, keyboard_key_entry_t{"Space", U"Space", keyboard_key_t::space}, keyboard_key_entry_t{"ArrowLeft", U"ArrowLeft", keyboard_key_t::left}, keyboard_key_entry_t{"ArrowRight", U"ArrowRight", keyboard_key_t::right}, keyboard_key_entry_t{"ArrowUp", U"ArrowUp", keyboard_key_t::up}, keyboard_key_entry_t{"ArrowDown", U"ArrowDown", keyboard_key_t::down}, keyboard_key_entry_t{"Left", U"Left", keyboard_key_t::left}, keyboard_key_entry_t{"Right", U"Right", keyboard_key_t::right}, keyboard_key_entry_t{"Up", U"Up", keyboard_key_t::up}, keyboard_key_entry_t{"Down", U"Down", keyboard_key_t::down}, keyboard_key_entry_t{"Home", U"Home", keyboard_key_t::home}, keyboard_key_entry_t{"End", U"End", keyboard_key_t::end}, keyboard_key_entry_t{"PageUp", U"PageUp", keyboard_key_t::page_up}, keyboard_key_entry_t{"PageDown", U"PageDown", keyboard_key_t::page_down}, keyboard_key_entry_t{"Insert", U"Insert", keyboard_key_t::insert}, keyboard_key_entry_t{"Delete", U"Delete", keyboard_key_t::delete_key}, keyboard_key_entry_t{"CapsLock", U"CapsLock", keyboard_key_t::caps_lock}, keyboard_key_entry_t{"NumLock", U"NumLock", keyboard_key_t::num_lock}, keyboard_key_entry_t{"ScrollLock", U"ScrollLock", keyboard_key_t::scroll_lock}, keyboard_key_entry_t{"Menu", U"Menu", keyboard_key_t::menu}, keyboard_key_entry_t{"F1", U"F1", keyboard_key_t::f1}, keyboard_key_entry_t{"F2", U"F2", keyboard_key_t::f2}, keyboard_key_entry_t{"F3", U"F3", keyboard_key_t::f3}, keyboard_key_entry_t{"F4", U"F4", keyboard_key_t::f4}, keyboard_key_entry_t{"F5", U"F5", keyboard_key_t::f5}, keyboard_key_entry_t{"F6", U"F6", keyboard_key_t::f6}, keyboard_key_entry_t{"F7", U"F7", keyboard_key_t::f7}, keyboard_key_entry_t{"F8", U"F8", keyboard_key_t::f8}, keyboard_key_entry_t{"F9", U"F9", keyboard_key_t::f9}, keyboard_key_entry_t{"F10", U"F10", keyboard_key_t::f10}, keyboard_key_entry_t{"F11", U"F11", keyboard_key_t::f11}, keyboard_key_entry_t{"F12", U"F12", keyboard_key_t::f12}, keyboard_key_entry_t{"F13", U"F13", keyboard_key_t::f13}, keyboard_key_entry_t{"F14", U"F14", keyboard_key_t::f14}, keyboard_key_entry_t{"F15", U"F15", keyboard_key_t::f15}, keyboard_key_entry_t{"F16", U"F16", keyboard_key_t::f16}, keyboard_key_entry_t{"F17", U"F17", keyboard_key_t::f17}, keyboard_key_entry_t{"F18", U"F18", keyboard_key_t::f18}, keyboard_key_entry_t{"F19", U"F19", keyboard_key_t::f19}, keyboard_key_entry_t{"F20", U"F20", keyboard_key_t::f20}, keyboard_key_entry_t{"F21", U"F21", keyboard_key_t::f21}, keyboard_key_entry_t{"F22", U"F22", keyboard_key_t::f22}, keyboard_key_entry_t{"F23", U"F23", keyboard_key_t::f23}, keyboard_key_entry_t{"F24", U"F24", keyboard_key_t::f24}};

    template <typename character_type>
    keyboard_key_t parse_keyboard_key_value(basic_string_view<character_type> text)
    {
        static const auto KEY_MAP = []()
        {
            unordered_map<basic_string_view<character_type>, keyboard_key_t> value;
            value.reserve(KEY_ENTRY_LIST.size());

            for(const auto &entry : KEY_ENTRY_LIST)
            {
                if constexpr(is_same_v<character_type, char>)
                {
                    value.emplace(entry.text, entry.key);
                }
                else
                {
                    value.emplace(entry.u32text, entry.key);
                }
            }

            return value;
        }();

        auto found = KEY_MAP.find(text);
        return (found == KEY_MAP.end()) ? keyboard_key_t::unknown : found->second;
    }

    keyboard_key_t parse_keyboard_key(string_view text)
    {
        return parse_keyboard_key_value(text);
    }

    keyboard_key_t parse_keyboard_key(u32string_view text)
    {
        return parse_keyboard_key_value(text);
    }
}