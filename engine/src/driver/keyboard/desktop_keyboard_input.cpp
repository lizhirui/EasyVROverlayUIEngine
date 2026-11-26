#include "desktop_keyboard_input.h"
#include "common/keyboard_key.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <utility>

using namespace std;

desktop_keyboard_input::desktop_keyboard_input(function<size_t(span<const desktop_keyboard_stroke_t>)> send) : send_stroke_list(send ? move(send) : send_native_stroke_list)
{
}

desktop_keyboard_input::~desktop_keyboard_input()
{
    try
    {
        release_key_list();
    }
    catch(...)
    {
    }
}

size_t desktop_keyboard_input::send_native_stroke_list(span<const desktop_keyboard_stroke_t> stroke_list)
{
    vector<INPUT> input_list;
    input_list.reserve(stroke_list.size());

    for(const auto &stroke : stroke_list)
    {
        INPUT input{};
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = stroke.virtual_key;
        input.ki.wScan = stroke.scan_code;
        input.ki.dwFlags = stroke.unicode ? KEYEVENTF_UNICODE : ((stroke.virtual_key == 0u) ? KEYEVENTF_SCANCODE : 0u);
        input.ki.dwFlags |= stroke.up ? KEYEVENTF_KEYUP : 0u;
        input.ki.dwFlags |= stroke.extended ? KEYEVENTF_EXTENDEDKEY : 0u;
        input.ki.dwExtraInfo = INJECTED_INPUT_MARKER;
        input_list.push_back(input);
    }

    return SendInput(static_cast<UINT>(input_list.size()), input_list.data(), static_cast<int32_t>(sizeof(INPUT)));
}

uint16_t desktop_keyboard_input::get_virtual_key(string_view name)
{
    if(name.starts_with("vk_"))
    {
        name.remove_prefix(3u);
        uint16_t code = 0u;
        const char *end = name.data() + name.size();
        auto result = from_chars(name.data(), end, code);
        return (((((result.ec == errc{}) && (result.ptr == end)) && (code >= 8u)) && (code < 255u)) && (code != VK_PACKET)) ? code : uint16_t{};
    }

    static constexpr array<uint16_t, static_cast<size_t>(keyboard_key_t::f1)> KEY_LIST{0u, VK_OEM_3, VK_BACK, VK_TAB, VK_RETURN, VK_LCONTROL, VK_LCONTROL, VK_RCONTROL, VK_LSHIFT, VK_LSHIFT, VK_RSHIFT, VK_LMENU, VK_LMENU, VK_RMENU, VK_LWIN, VK_LWIN, VK_RWIN, VK_PAUSE, VK_ESCAPE, VK_SPACE, VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_HOME, VK_END, VK_PRIOR, VK_NEXT, VK_INSERT, VK_DELETE, VK_CAPITAL, VK_NUMLOCK, VK_SCROLL, VK_APPS};
    auto key = parse_keyboard_key(name);

    if(key != keyboard_key_t::unknown)
    {
        auto index = static_cast<size_t>(key);
        return (index < KEY_LIST.size()) ? KEY_LIST[index] : static_cast<uint16_t>(static_cast<size_t>(VK_F1) + (index - KEY_LIST.size()));
    }

    if(name.size() == 1u)
    {
        char character = name.front();

        if((character >= 'a') && (character <= 'z'))
        {
            return static_cast<uint16_t>('A' + (character - 'a'));
        }

        if(((character >= '0') && (character <= '9')) || ((character >= 'A') && (character <= 'Z')))
        {
            return static_cast<uint16_t>(character);
        }

        static constexpr string_view OEM_CHARACTER_LIST = "-=[]\\;',./";
        static constexpr array<uint16_t, OEM_CHARACTER_LIST.size()> OEM_KEY_LIST{VK_OEM_MINUS, VK_OEM_PLUS, VK_OEM_4, VK_OEM_6, VK_OEM_5, VK_OEM_1, VK_OEM_7, VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_2};
        size_t index = OEM_CHARACTER_LIST.find(character);
        return (index == string_view::npos) ? uint16_t{} : OEM_KEY_LIST[index];
    }

    if(name.starts_with("numpad_"))
    {
        name.remove_prefix(7u);

        if((name.size() == 1u) && ((name.front() >= '0') && (name.front() <= '9')))
        {
            return static_cast<uint16_t>(VK_NUMPAD0 + (name.front() - '0'));
        }

        static constexpr array<string_view, 10u> NUMPAD_NAME_LIST{"add", "plus", "subtract", "minus", "multiply", "divide", "decimal", "dot", "period", "enter"};
        static constexpr array<uint16_t, NUMPAD_NAME_LIST.size()> NUMPAD_KEY_LIST{VK_ADD, VK_ADD, VK_SUBTRACT, VK_SUBTRACT, VK_MULTIPLY, VK_DIVIDE, VK_DECIMAL, VK_DECIMAL, VK_DECIMAL, VK_RETURN};
        auto found = ranges::find(NUMPAD_NAME_LIST, name);
        return (found == NUMPAD_NAME_LIST.end()) ? uint16_t{} : NUMPAD_KEY_LIST[static_cast<size_t>(found - NUMPAD_NAME_LIST.begin())];
    }

    if(name == "Clear")
    {
        return VK_CLEAR;
    }

    return (name == "PrintScreen") ? static_cast<uint16_t>(VK_SNAPSHOT) : uint16_t{};
}

desktop_keyboard_stroke_t desktop_keyboard_input::make_virtual_stroke(uint16_t key)
{
    static constexpr uint32_t EXTENDED_SCAN_PREFIX = 0xe000u;
    static constexpr uint32_t SCAN_PREFIX_MASK = 0xff00u;
    uint32_t scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC_EX);
    return {key, 0u, (scan & SCAN_PREFIX_MASK) == EXTENDED_SCAN_PREFIX};
}

size_t desktop_keyboard_input::apply_stroke_list(span<const desktop_keyboard_stroke_t> stroke_list)
{
    if(stroke_list.empty())
    {
        return 0u;
    }

    held_key_list.reserve(held_key_list.size() + stroke_list.size());
    size_t sent = min(send_stroke_list(stroke_list), stroke_list.size());

    for(const auto &stroke : stroke_list.first(sent))
    {
        auto found = ranges::find_if(held_key_list, [&stroke](const desktop_keyboard_stroke_t &held)
        {
            return (held.virtual_key == stroke.virtual_key) && ((held.scan_code == stroke.scan_code) && (held.extended == stroke.extended));
        });

        if(stroke.up && (found != held_key_list.end()))
        {
            held_key_list.erase(found);
        }
        else if(!stroke.up && (found == held_key_list.end()))
        {
            held_key_list.push_back(stroke);
        }
    }

    return sent;
}

bool desktop_keyboard_input::send_key(const desktop_keyboard_command_t &command, string_view name)
{
    static constexpr uint32_t SCAN_CODE_MASK = 0xffu;
    static constexpr uint32_t SCAN_PREFIX_MASK = 0xff00u;
    static constexpr uint32_t EXTENDED_SCAN_PREFIX = 0xe000u;
    bool down = command.action == desktop_keyboard_action_t::key_down;
    desktop_keyboard_stroke_t stroke;

    if(command.scan_code != 0u)
    {
        uint32_t prefix = command.scan_code & SCAN_PREFIX_MASK;
        uint32_t scan = command.scan_code & SCAN_CODE_MASK;

        if((!name.empty() || (command.scan_code > 0xffffu)) || ((scan == 0u) || ((prefix != 0u) && (prefix != EXTENDED_SCAN_PREFIX))))
        {
            return false;
        }

        stroke = {0u, static_cast<uint16_t>(scan), prefix == EXTENDED_SCAN_PREFIX};
    }
    else
    {
        uint16_t key = get_virtual_key(name);

        if(key == 0u)
        {
            return false;
        }

        stroke = make_virtual_stroke(key);
        stroke.extended = stroke.extended || (name == "numpad_enter");
    }

    if(!down)
    {
        auto held = ranges::find_if(held_key_list, [&stroke](const desktop_keyboard_stroke_t &candidate)
        {
            return (candidate.virtual_key == stroke.virtual_key) && ((candidate.scan_code == stroke.scan_code) && (candidate.extended == stroke.extended));
        });

        stroke.up = true;
        return (held == held_key_list.end()) || (apply_stroke_list(span(&stroke, 1u)) == 1u);
    }

    static constexpr array<uint32_t, 4u> MODIFIER_MASK_LIST{desktop_keyboard_command_t::SHIFT, desktop_keyboard_command_t::CONTROL, desktop_keyboard_command_t::ALT, desktop_keyboard_command_t::META};
    static constexpr array<uint16_t, MODIFIER_MASK_LIST.size()> LEFT_KEY_LIST{VK_LSHIFT, VK_LCONTROL, VK_LMENU, VK_LWIN};
    static constexpr array<uint16_t, MODIFIER_MASK_LIST.size()> RIGHT_KEY_LIST{VK_RSHIFT, VK_RCONTROL, VK_RMENU, VK_RWIN};
    array<desktop_keyboard_stroke_t, (MODIFIER_MASK_LIST.size() * 2u) + 1u> stroke_list{};
    size_t modifier_count = 0u;

    for(size_t index = 0u;index < MODIFIER_MASK_LIST.size();index++)
    {
        if((command.modifier_mask & MODIFIER_MASK_LIST[index]) == 0u)
        {
            continue;
        }

        auto left = LEFT_KEY_LIST[index];
        auto right = RIGHT_KEY_LIST[index];

        auto is_modifier = [left, right](const desktop_keyboard_stroke_t &item)
        {
            uint32_t key = item.virtual_key;

            if((key == 0u) && !item.unicode)
            {
                uint32_t scan = static_cast<uint32_t>(item.scan_code) | (item.extended ? EXTENDED_SCAN_PREFIX : 0u);
                key = static_cast<uint32_t>(MapVirtualKeyW(scan, MAPVK_VSC_TO_VK_EX));
            }

            return (key == static_cast<uint32_t>(left)) || (key == static_cast<uint32_t>(right));
        };

        if(!is_modifier(stroke) && (ranges::find_if(held_key_list, is_modifier) == held_key_list.end()))
        {
            stroke_list[modifier_count] = make_virtual_stroke(left);
            modifier_count++;
        }
    }

    stroke_list[modifier_count] = stroke;

    for(size_t index = 0u;index < modifier_count;index++)
    {
        auto &release = stroke_list[(modifier_count + 1u) + index];
        release = stroke_list[(modifier_count - 1u) - index];
        release.up = true;
    }

    auto batch = span(stroke_list).first((modifier_count * 2u) + 1u);
    size_t sent = apply_stroke_list(batch);

    if(sent < batch.size())
    {
        size_t first_release = max(sent, modifier_count + 1u);

        for(auto release : batch.subspan(first_release))
        {
            if(ranges::find(held_key_list, release.virtual_key, &desktop_keyboard_stroke_t::virtual_key) != held_key_list.end())
            {
                apply_stroke_list(span(&release, 1u));
            }
        }
    }

    return sent == batch.size();
}

bool desktop_keyboard_input::submit_text(string_view value)
{
    if(value.empty())
    {
        return true;
    }

    int32_t size = static_cast<int32_t>(value.size());
    int32_t count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, nullptr, 0);

    if(count <= 0)
    {
        return false;
    }

    wstring text(static_cast<size_t>(count), L'\0');

    if(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, text.data(), count) != count)
    {
        return false;
    }

    vector<desktop_keyboard_stroke_t> stroke_list;
    stroke_list.reserve(text.size() * 2u);

    for(wchar_t unit : text)
    {
        stroke_list.push_back({0u, static_cast<uint16_t>(unit), false, false, true});
        stroke_list.push_back({0u, static_cast<uint16_t>(unit), false, true, true});
    }

    size_t sent = min(send_stroke_list(stroke_list), stroke_list.size());

    if((sent % 2u) != 0u)
    {
        send_stroke_list(span(stroke_list).subspan(sent, 1u));
    }

    return sent == stroke_list.size();
}

bool desktop_keyboard_input::release_key_list()
{
    vector<desktop_keyboard_stroke_t> release_list(held_key_list.rbegin(), held_key_list.rend());

    for(auto &stroke : release_list)
    {
        stroke.up = true;
    }

    return apply_stroke_list(release_list) == release_list.size();
}

vector<desktop_keyboard_stroke_t> desktop_keyboard_input::take_held_key_list()
{
    vector<desktop_keyboard_stroke_t> taken;
    taken.swap(held_key_list);
    return taken;
}

bool desktop_keyboard_input::release_stroke_list(vector<desktop_keyboard_stroke_t> &stroke_list)
{
    if(stroke_list.empty())
    {
        return true;
    }

    vector<desktop_keyboard_stroke_t> release_list(stroke_list.rbegin(), stroke_list.rend());

    for(auto &stroke : release_list)
    {
        stroke.up = true;
    }

    size_t released = min(send_stroke_list(release_list), release_list.size());
    stroke_list.resize(stroke_list.size() - released);
    return stroke_list.empty();
}

bool desktop_keyboard_input::send_keyboard(const desktop_keyboard_command_t &command, string_view value)
{
    if((command.modifier_mask & ~desktop_keyboard_command_t::MODIFIER_MASK) != 0u)
    {
        return false;
    }

    if((command.action == desktop_keyboard_action_t::key_down) || (command.action == desktop_keyboard_action_t::key_up))
    {
        return (value.size() <= desktop_keyboard_command_t::MAXIMUM_KEY_SIZE) && send_key(command, value);
    }

    if((command.scan_code != 0u) || (command.modifier_mask != 0u))
    {
        return false;
    }

    if(command.action == desktop_keyboard_action_t::submit_text)
    {
        return (value.size() <= desktop_keyboard_command_t::MAXIMUM_TEXT_SIZE) && submit_text(value);
    }

    return (command.action == desktop_keyboard_action_t::release) && (value.empty() && release_key_list());
}