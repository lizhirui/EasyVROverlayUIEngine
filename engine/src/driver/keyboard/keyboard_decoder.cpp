#include "keyboard_decoder.h"
#include "common/text_encoding.h"
#include <Windows.h>
#include <kbd.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <unordered_map>

using namespace std;

u32string keyboard_decoder::get_key_name(uint32_t key)
{
    static constexpr uint32_t KEYBOARD_KEY_FIRST_DIGIT = static_cast<uint32_t>('0');
    static constexpr uint32_t KEYBOARD_KEY_LAST_DIGIT = static_cast<uint32_t>('9');
    static constexpr uint32_t KEYBOARD_KEY_FIRST_LETTER = static_cast<uint32_t>('A');
    static constexpr uint32_t KEYBOARD_KEY_LAST_LETTER = static_cast<uint32_t>('Z');
    static constexpr uint32_t LOWERCASE_KEY_OFFSET = static_cast<uint32_t>('a' - 'A');
    static const unordered_map<uint32_t, u32string> NAME_MAP{{VK_BACK, U"Backspace"}, {VK_TAB, U"Tab"}, {VK_RETURN, U"Enter"}, {VK_SHIFT, U"Shift"}, {VK_LSHIFT, U"Shift"}, {VK_RSHIFT, U"Shift"}, {VK_CONTROL, U"Ctrl"}, {VK_LCONTROL, U"Ctrl"}, {VK_RCONTROL, U"Ctrl"}, {VK_MENU, U"Alt"}, {VK_LMENU, U"Alt"}, {VK_RMENU, U"Alt"}, {VK_LWIN, U"Meta"}, {VK_RWIN, U"Meta"}, {VK_CAPITAL, U"CapsLock"}, {VK_NUMLOCK, U"NumLock"}, {VK_SCROLL, U"ScrollLock"}, {VK_PAUSE, U"Pause"}, {VK_SNAPSHOT, U"PrintScreen"}, {VK_ESCAPE, U"Escape"}, {VK_SPACE, U"Space"}, {VK_PRIOR, U"PageUp"}, {VK_NEXT, U"PageDown"}, {VK_END, U"End"}, {VK_HOME, U"Home"}, {VK_LEFT, U"Left"}, {VK_UP, U"Up"}, {VK_RIGHT, U"Right"}, {VK_DOWN, U"Down"}, {VK_INSERT, U"Insert"}, {VK_DELETE, U"Delete"}};

    if(((key >= KEYBOARD_KEY_FIRST_DIGIT) && (key <= KEYBOARD_KEY_LAST_DIGIT)) || ((key >= KEYBOARD_KEY_FIRST_LETTER) && (key <= KEYBOARD_KEY_LAST_LETTER)))
    {
        return u32string(1u, static_cast<char32_t>((key >= KEYBOARD_KEY_FIRST_LETTER) ? (key + LOWERCASE_KEY_OFFSET) : key));
    }

    if((key >= VK_F1) && (key <= VK_F24))
    {
        return U"F" + convert_str_to_u32str(to_string((key - static_cast<uint32_t>(VK_F1)) + uint32_t{1u}));
    }

    auto found = NAME_MAP.find(key);
    return (found == NAME_MAP.end()) ? (U"vk_" + convert_str_to_u32str(to_string(key))) : found->second;
}

class keyboard_decoder::implementation
{
    private:
        static constexpr wchar_t KEYBOARD_LAYOUT_REGISTRY[] = L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts";
        static constexpr wchar_t LAYOUT_FILE_VALUE_NAME[] = L"Layout File";
        static constexpr wchar_t LAYOUT_ID_VALUE_NAME[] = L"Layout Id";
        static constexpr char LAYOUT_DESCRIPTOR_NAME[] = "KbdLayerDescriptor";
        static constexpr int32_t LAYOUT_IDENTIFIER_WIDTH = 8;
        static constexpr uint32_t IDENTIFIER_WORD_MASK = 0xffffu;
        static constexpr uint32_t IDENTIFIER_WORD_SHIFT = 16u;
        static constexpr uint32_t VARIANT_IDENTIFIER_FIRST = 0xf000u;
        static constexpr uint32_t VARIANT_IDENTIFIER_MASK = 0x0fffu;
        static constexpr size_t KEYBOARD_STATE_SIZE = 256u;
        static constexpr size_t NATIVE_LAYOUT_TEXT_CAPACITY = static_cast<size_t>(numeric_limits<uint8_t>::max()) + size_t{1u};
        static constexpr uint32_t TO_UNICODE_DO_NOT_CHANGE_STATE = 4u;
        static constexpr uint8_t KEY_DOWN_MASK = 0x80u;
        static constexpr uint8_t KEY_TOGGLE_MASK = 0x01u;
        static constexpr uint32_t FIRST_PRINTABLE_CHARACTER = 0x20u;
        static constexpr uint32_t DELETE_CHARACTER = 0x7fu;
        HKL current_layout = nullptr;
        HMODULE module = nullptr;
        const KBDTABLES *table = nullptr;
        wchar_t pending_dead = L'\0';
        friend class keyboard_decoder;

        wstring read_registry_text(const wstring &path, const wchar_t *name)
        {
            DWORD size = 0u;
            LSTATUS status = RegGetValueW(HKEY_LOCAL_MACHINE, path.c_str(), name, RRF_RT_REG_SZ, nullptr, nullptr, &size);

            if((status != ERROR_SUCCESS) && (status != ERROR_MORE_DATA))
            {
                return {};
            }

            for(;;)
            {
                DWORD capacity = size;
                size_t character_count = (static_cast<size_t>(capacity) / sizeof(wchar_t)) + (((static_cast<size_t>(capacity) % sizeof(wchar_t)) != 0u) ? size_t{1u} : size_t{0u});
                wstring buffer(character_count, L'\0');
                status = RegGetValueW(HKEY_LOCAL_MACHINE, path.c_str(), name, RRF_RT_REG_SZ, nullptr, buffer.data(), &size);

                if(status == ERROR_MORE_DATA)
                {
                    if(size <= capacity)
                    {
                        return {};
                    }

                    continue;
                }

                if(status != ERROR_SUCCESS)
                {
                    return {};
                }

                buffer.resize(static_cast<size_t>(size) / sizeof(wchar_t));
                buffer.erase(find(buffer.begin(), buffer.end(), L'\0'), buffer.end());
                return buffer;
            }
        }

        bool enumerate_registry_name(HKEY registry, uint32_t index, wstring &name)
        {
            name.resize(1u);

            for(;;)
            {
                DWORD capacity = static_cast<DWORD>(name.size());
                DWORD size = capacity;
                LSTATUS status = RegEnumKeyExW(registry, index, name.data(), &size, nullptr, nullptr, nullptr, nullptr);

                if(status == ERROR_SUCCESS)
                {
                    name.resize(static_cast<size_t>(size));
                    return true;
                }

                if((status != ERROR_MORE_DATA) || (capacity == numeric_limits<DWORD>::max()))
                {
                    return false;
                }

                uint64_t next_capacity = max(static_cast<uint64_t>(capacity) * uint64_t{2u}, static_cast<uint64_t>(size) + uint64_t{1u});
                next_capacity = min(next_capacity, static_cast<uint64_t>(numeric_limits<DWORD>::max()));
                name.resize(static_cast<size_t>(next_capacity));
            }
        }

        wstring format_identifier(uint32_t identifier)
        {
            wostringstream result;
            (((result << hex) << setfill(L'0')) << setw(LAYOUT_IDENTIFIER_WIDTH)) << identifier;
            return result.str();
        }

        wstring get_layout_file(HKL layout)
        {
            uint32_t identifier = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layout));
            uint32_t language = identifier & IDENTIFIER_WORD_MASK;
            uint32_t variant = (identifier >> IDENTIFIER_WORD_SHIFT) & IDENTIFIER_WORD_MASK;

            if(variant < VARIANT_IDENTIFIER_FIRST)
            {
                return read_registry_text((wstring(KEYBOARD_LAYOUT_REGISTRY) + L"\\") + format_identifier(language), LAYOUT_FILE_VALUE_NAME);
            }

            HKEY registry = nullptr;

            if(RegOpenKeyExW(HKEY_LOCAL_MACHINE, KEYBOARD_LAYOUT_REGISTRY, 0u, KEY_READ, &registry) != ERROR_SUCCESS)
            {
                return {};
            }

            unique_ptr<remove_pointer_t<HKEY>, decltype(&RegCloseKey)> registry_owner(registry, &RegCloseKey);
            wstring file;

            for(uint32_t index = 0u;;index++)
            {
                wstring name;

                if(!enumerate_registry_name(registry, index, name))
                {
                    break;
                }

                wstring path = (wstring(KEYBOARD_LAYOUT_REGISTRY) + L"\\") + name;
                wstring layout_id = read_registry_text(path, LAYOUT_ID_VALUE_NAME);
                uint32_t candidate = 0u;
                uint32_t candidate_variant = 0u;
                (wistringstream(name) >> hex) >> candidate;
                (wistringstream(layout_id) >> hex) >> candidate_variant;

                if(((candidate & IDENTIFIER_WORD_MASK) == language) && (!layout_id.empty() && (candidate_variant == (variant & VARIANT_IDENTIFIER_MASK))))
                {
                    file = read_registry_text(path, LAYOUT_FILE_VALUE_NAME);
                    break;
                }

                if(index == numeric_limits<uint32_t>::max())
                {
                    break;
                }
            }

            return file;
        }

        void release_layout()
        {
            table = nullptr;

            if(module != nullptr)
            {
                FreeLibrary(module);
                module = nullptr;
            }

            current_layout = nullptr;
            pending_dead = L'\0';
        }

        void select_layout(HKL layout)
        {
            if(layout == current_layout)
            {
                return;
            }

            release_layout();
            current_layout = layout;
            wstring file = get_layout_file(layout);

            if(file.empty())
            {
                return;
            }

            module = LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);

            if(module == nullptr)
            {
                return;
            }

            auto descriptor = bit_cast<PKBDTABLES(WINAPI *)()>(GetProcAddress(module, LAYOUT_DESCRIPTOR_NAME));

            if(descriptor != nullptr)
            {
                table = descriptor();
            }
        }

        uint8_t get_modifier_bit(const keyboard_packet_t &packet)
        {
            uint8_t result = 0u;

            if(table->pCharModifiers->pVkToBit == nullptr)
            {
                return result;
            }

            for(auto entry = table->pCharModifiers->pVkToBit;entry->Vk != 0u;entry++)
            {
                if((((entry->Vk == VK_SHIFT) && packet.shift) || ((entry->Vk == VK_CONTROL) && packet.ctrl)) || ((entry->Vk == VK_MENU) && packet.alt))
                {
                    result |= entry->ModBits;
                }
            }

            return result;
        }

        wchar_t read_character(const uint8_t *row, size_t modification)
        {
            wchar_t character = L'\0';
            memcpy(&character, (row + offsetof(VK_TO_WCHARS1, wch)) + (modification * sizeof(wchar_t)), sizeof(character));
            return character;
        }

        wstring get_ligature(uint32_t key, uint8_t modification)
        {
            if((table->pLigature == nullptr) || (table->cbLgEntry == 0u))
            {
                return {};
            }

            auto row = reinterpret_cast<const uint8_t *>(table->pLigature);

            while(row[0u] != 0u)
            {
                const auto *entry = reinterpret_cast<const LIGATURE1 *>(row);

                if((static_cast<uint32_t>(entry->VirtualKey) == key) && (entry->ModificationNumber == static_cast<uint16_t>(modification)))
                {
                    wstring result;

                    for(size_t index = 0u;index < static_cast<size_t>(table->nLgMax);index++)
                    {
                        wchar_t character = L'\0';
                        memcpy(&character, (row + offsetof(LIGATURE1, wch)) + (index * sizeof(wchar_t)), sizeof(character));

                        if(character != WCH_NONE)
                        {
                            result.push_back(character);
                        }
                    }

                    return result;
                }

                row += table->cbLgEntry;
            }

            return {};
        }

        wstring get_key_text(const keyboard_packet_t &packet, bool &dead)
        {
            uint8_t modifier = get_modifier_bit(packet);

            for(auto character_table = table->pVkToWcharTable;character_table->pVkToWchars != nullptr;character_table++)
            {
                auto row = reinterpret_cast<const uint8_t *>(character_table->pVkToWchars);

                while(row[0u] != 0u)
                {
                    if(static_cast<uint32_t>(row[0u]) == packet.key)
                    {
                        uint8_t selected_modifier = modifier;
                        bool use_caps_row = packet.caps_lock && ((row[1u] & SGCAPS) != 0u);

                        if(packet.caps_lock && ((((row[1u] & CAPLOK) != 0u) && !packet.alt_gr) || (((row[1u] & CAPLOKALTGR) != 0u) && packet.alt_gr)))
                        {
                            selected_modifier ^= static_cast<uint8_t>(KBDSHIFT);
                        }

                        if(static_cast<uint16_t>(selected_modifier) > table->pCharModifiers->wMaxModBits)
                        {
                            return {};
                        }

                        uint8_t modification = table->pCharModifiers->ModNumber[selected_modifier];

                        if(modification >= character_table->nModifications)
                        {
                            return {};
                        }

                        if(use_caps_row)
                        {
                            row += character_table->cbSize;
                        }

                        wchar_t character = read_character(row, modification);

                        if(character == WCH_NONE)
                        {
                            return {};
                        }

                        if(character == WCH_DEAD)
                        {
                            dead = true;
                            character = read_character(row + character_table->cbSize, modification);
                        }
                        else if(character == WCH_LGTR)
                        {
                            return get_ligature(packet.key, modification);
                        }

                        return wstring(1u, character);
                    }

                    row += character_table->cbSize;
                }
            }

            return {};
        }

        wstring compose_text(const wstring &text, bool dead)
        {
            if(text.empty())
            {
                return {};
            }

            wstring result;
            wchar_t character = text.front();

            if(pending_dead != L'\0')
            {
                uint32_t pair = (static_cast<uint32_t>(pending_dead) << IDENTIFIER_WORD_SHIFT) | static_cast<uint32_t>(character);

                if(table->pDeadKey != nullptr)
                {
                    for(auto entry = table->pDeadKey;entry->dwBoth != 0u;entry++)
                    {
                        if(entry->dwBoth == pair)
                        {
                            pending_dead = ((entry->uFlags & DKF_DEAD) != 0u) ? entry->wchComposed : L'\0';
                            return (pending_dead == L'\0') ? (wstring(1u, entry->wchComposed) + text.substr(1u)) : wstring{};
                        }
                    }
                }

                result.push_back(exchange(pending_dead, L'\0'));
                dead = false;
            }

            if(dead)
            {
                pending_dead = character;
            }
            else
            {
                result += text;
            }

            return result;
        }

        wstring translate_native_packet(const keyboard_packet_t &packet)
        {
            pending_dead = L'\0';
            array<uint8_t, KEYBOARD_STATE_SIZE> key_state{};
            key_state[packet.key] = KEY_DOWN_MASK;
            key_state[VK_SHIFT] = packet.shift ? KEY_DOWN_MASK : uint8_t{0u};
            key_state[VK_CONTROL] = packet.ctrl ? KEY_DOWN_MASK : uint8_t{0u};
            key_state[VK_MENU] = packet.alt ? KEY_DOWN_MASK : uint8_t{0u};
            key_state[VK_RMENU] = packet.alt_gr ? KEY_DOWN_MASK : uint8_t{0u};
            key_state[VK_CAPITAL] = packet.caps_lock ? KEY_TOGGLE_MASK : uint8_t{0u};
            key_state[VK_NUMLOCK] = packet.num_lock ? KEY_TOGGLE_MASK : uint8_t{0u};
            array<wchar_t, NATIVE_LAYOUT_TEXT_CAPACITY> buffer{};
            uint32_t scan = (packet.scan == 0u) ? MapVirtualKeyExW(packet.key, MAPVK_VK_TO_VSC, current_layout) : packet.scan;
            int32_t count = ToUnicodeEx(packet.key, scan, key_state.data(), buffer.data(), static_cast<int32_t>(buffer.size()), TO_UNICODE_DO_NOT_CHANGE_STATE, current_layout);

            if(count < 0)
            {
                return (buffer[0u] == L'\0') ? wstring{} : wstring(1u, buffer[0u]);
            }

            return wstring(buffer.data(), min(static_cast<size_t>(count), buffer.size()));
        }

        u32string translate_packet(const keyboard_packet_t &packet, HKL layout)
        {
            if((((!packet.down || packet.win) || ((packet.ctrl || packet.alt) && !packet.alt_gr)) || (packet.key < FIRST_PRINTABLE_CHARACTER)) || (static_cast<size_t>(packet.key) >= KEYBOARD_STATE_SIZE))
            {
                return {};
            }

            select_layout(layout);
            wstring result;

            if((table == nullptr) || ((table->pCharModifiers == nullptr) || (table->pVkToWcharTable == nullptr)))
            {
                result = translate_native_packet(packet);
            }
            else
            {
                bool dead = false;
                wstring text = get_key_text(packet, dead);
                result = compose_text(text, dead);
            }

            erase_if(result, [](wchar_t character)
            {
                uint32_t scalar = static_cast<uint32_t>(character);
                return (scalar < FIRST_PRINTABLE_CHARACTER) || (scalar == DELETE_CHARACTER);
            });

            return convert_wstr_to_u32str(result);
        }

    public:
        implementation() = default;

        ~implementation()
        {
            release_layout();
        }
};

keyboard_decoder::keyboard_decoder() : state(make_unique<implementation>())
{
}

keyboard_decoder::~keyboard_decoder() = default;

void keyboard_decoder::reset_state()
{
    state->pending_dead = L'\0';
}

u32string keyboard_decoder::decode_text(const keyboard_packet_t &packet, uintptr_t layout)
{
    HKL selected_layout = reinterpret_cast<HKL>(layout);

    if(selected_layout == nullptr)
    {
        HWND foreground = GetForegroundWindow();
        DWORD thread = GetWindowThreadProcessId(foreground, nullptr);
        selected_layout = GetKeyboardLayout(thread);
    }

    return state->translate_packet(packet, selected_layout);
}