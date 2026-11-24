#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

enum class desktop_keyboard_action_t : uint32_t
{
    key_down = 1u,
    key_up = 2u,
    submit_text = 3u,
    release = 4u
};

struct desktop_keyboard_command_t
{
    static constexpr uint32_t SHIFT = 1u;
    static constexpr uint32_t CONTROL = 2u;
    static constexpr uint32_t ALT = 4u;
    static constexpr uint32_t META = 8u;
    static constexpr uint32_t MODIFIER_MASK = (SHIFT | CONTROL) | (ALT | META);
    static constexpr size_t MAXIMUM_TEXT_SIZE = 65536u;
    static constexpr size_t MAXIMUM_KEY_SIZE = 32u;
    desktop_keyboard_action_t action = desktop_keyboard_action_t::release;
    uint32_t modifier_mask = 0u;
    uint32_t scan_code = 0u;
};

struct desktop_keyboard_stroke_t
{
    uint16_t virtual_key = 0u;
    uint16_t scan_code = 0u;
    bool extended = false;
    bool up = false;
    bool unicode = false;
};

class desktop_keyboard_input
{
    private:
        std::function<size_t(std::span<const desktop_keyboard_stroke_t>)> send_stroke_list;
        std::vector<desktop_keyboard_stroke_t> held_key_list;

        static size_t send_native_stroke_list(std::span<const desktop_keyboard_stroke_t> stroke_list);
        static uint16_t get_virtual_key(std::string_view name);
        static desktop_keyboard_stroke_t make_virtual_stroke(uint16_t key);
        size_t apply_stroke_list(std::span<const desktop_keyboard_stroke_t> stroke_list);
        bool send_key(const desktop_keyboard_command_t &command, std::string_view name);
        bool submit_text(std::string_view value);
        bool release_key_list();

    public:
        static constexpr uintptr_t INJECTED_INPUT_MARKER = 0x4556524bu;

        explicit desktop_keyboard_input(std::function<size_t(std::span<const desktop_keyboard_stroke_t>)> send = {});
        ~desktop_keyboard_input();
        desktop_keyboard_input(const desktop_keyboard_input &) = delete;
        desktop_keyboard_input &operator=(const desktop_keyboard_input &) = delete;
        bool send_keyboard(const desktop_keyboard_command_t &command, std::string_view value = {});
        std::vector<desktop_keyboard_stroke_t> take_held_key_list();
        bool release_stroke_list(std::vector<desktop_keyboard_stroke_t> &stroke_list);
};