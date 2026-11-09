#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

using std::array;

struct keyboard_lease_t
{
    uint64_t window_id = 0u;
    uint64_t epoch = 0u;
    uint64_t deadline = 0u;

    bool is_same_input_context(const keyboard_lease_t &other) const;
};

struct keyboard_packet_t
{
    keyboard_lease_t owner;
    uint64_t captured = 0u;
    uint32_t key = 0u;
    uint32_t scan = 0u;
    bool down = false;
    bool repeat = false;
    bool ime_switch = false;
    bool language_switch = false;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    bool win = false;
    bool alt_gr = false;
    bool caps_lock = false;
    bool num_lock = false;

    bool is_ime_status() const;
    bool is_expired(uint64_t now) const;
};

class keyboard_policy
{
    private:
        static constexpr uint32_t PHYSICAL_MODE_SHORTCUT_KEY = 0x13u;
        static constexpr uint32_t CONTROL_BREAK_KEY = 0x03u;
        static constexpr uint32_t SHIFT_KEY = 0x10u;
        static constexpr uint32_t CONTROL_KEY = 0x11u;
        static constexpr uint32_t ALT_KEY = 0x12u;
        static constexpr uint32_t LEFT_SHIFT_KEY = 0xa0u;
        static constexpr uint32_t RIGHT_SHIFT_KEY = 0xa1u;
        static constexpr uint32_t LEFT_CONTROL_KEY = 0xa2u;
        static constexpr uint32_t RIGHT_CONTROL_KEY = 0xa3u;
        static constexpr uint32_t LEFT_ALT_KEY = 0xa4u;
        static constexpr uint32_t RIGHT_ALT_KEY = 0xa5u;
        static constexpr size_t KEYBOARD_KEY_COUNT = 256u;
        array<keyboard_lease_t, KEYBOARD_KEY_COUNT> captured;
        array<bool, KEYBOARD_KEY_COUNT> passed{};
        array<bool, KEYBOARD_KEY_COUNT> held{};
        array<bool, KEYBOARD_KEY_COUNT> shortcut_down{};
        keyboard_lease_t ime_shortcut_owner;
        uint64_t physical_epoch = 0u;
        bool ime_ctrl_down = false;
        bool ime_shift_down = false;
        bool ime_alt_down = false;
        std::optional<bool> ime_shortcut_language;
        bool ime_shortcut_blocked = false;
        bool acknowledged_physical = false;
        std::optional<bool> pending_physical;
        bool body_reset_requested = false;
        bool desktop_requested = false;

        static bool is_ime_shortcut_key(uint32_t key);
        bool process_global_shortcut(const keyboard_packet_t &packet, bool was_held);
        bool process_ime_shortcut(keyboard_packet_t &packet, uint64_t now);

    public:
        bool physical = false;
        bool listening = false;
        keyboard_lease_t focus;

        void seed(uint32_t key, bool down, bool physical_key = true);
        void set_physical_mode(bool enabled);
        uint64_t get_physical_epoch() const;
        std::optional<bool> synchronize_mode(bool runtime_physical);
        bool is_active(uint64_t now) const;
        bool consume_body_reset_request();
        bool consume_desktop_request();
        bool filter(keyboard_packet_t packet, uint64_t now, bool (*offer)(void *, const keyboard_packet_t &), void *context);
};