#pragma once

#include "common/screenshot_target.h"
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
    bool alt_tap = false;
    bool caps_lock = false;
    bool num_lock = false;

    bool is_ime_status() const;
    bool is_expired(uint64_t now) const;
    bool is_deliverable(const keyboard_lease_t &focus, bool physical_mode, uint64_t now) const;
};

class keyboard_policy
{
    private:
        enum class modifier_group_t
        {
            shift,
            control,
            alt,
            meta,
            count
        };

        static constexpr uint32_t KEYBOARD_KEY_PHYSICAL_MODE_SHORTCUT = 0x13u;
        static constexpr uint32_t KEYBOARD_KEY_CONTROL_BREAK = 0x03u;
        static constexpr uint32_t KEYBOARD_KEY_PRINT_SCREEN = 0x2cu;
        static constexpr uint32_t KEYBOARD_KEY_SHIFT = 0x10u;
        static constexpr uint32_t KEYBOARD_KEY_CONTROL = 0x11u;
        static constexpr uint32_t KEYBOARD_KEY_ALT = 0x12u;
        static constexpr uint32_t KEYBOARD_KEY_LEFT_SHIFT = 0xa0u;
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_SHIFT = 0xa1u;
        static constexpr uint32_t KEYBOARD_KEY_LEFT_CONTROL = 0xa2u;
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_CONTROL = 0xa3u;
        static constexpr uint32_t KEYBOARD_KEY_LEFT_ALT = 0xa4u;
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_ALT = 0xa5u;
        static constexpr uint32_t KEYBOARD_KEY_LEFT_META = 0x5bu;
        static constexpr uint32_t KEYBOARD_KEY_RIGHT_META = 0x5cu;
        static constexpr size_t KEYBOARD_KEY_COUNT = 256u;
        array<keyboard_lease_t, KEYBOARD_KEY_COUNT> captured;
        array<bool, KEYBOARD_KEY_COUNT> passed{};
        array<bool, KEYBOARD_KEY_COUNT> held{};
        array<bool, KEYBOARD_KEY_COUNT> shortcut_down{};
        array<bool, KEYBOARD_KEY_COUNT> delivered_key{};
        array<size_t, static_cast<size_t>(modifier_group_t::count)> delivered_modifier_count{};
        keyboard_lease_t ime_shortcut_owner;
        uint64_t physical_epoch = 0u;
        bool ime_ctrl_down = false;
        bool ime_shift_down = false;
        bool ime_alt_down = false;
        bool alt_tap_candidate = false;
        std::optional<bool> ime_shortcut_language;
        bool ime_shortcut_blocked = false;
        bool acknowledged_physical = false;
        std::optional<bool> pending_physical;
        bool body_reset_requested = false;
        bool desktop_requested = false;
        bool pause_control_down = false;
        bool pause_control_released = false;
        screenshot_target_t screenshot_target = screenshot_target_t::none;
        keyboard_lease_t screenshot_owner;

        static bool is_ime_shortcut_key(uint32_t key);
        static std::optional<modifier_group_t> get_modifier_group(uint32_t key);
        bool has_active_non_ime_held_key() const;
        bool process_global_shortcut(const keyboard_packet_t &packet, bool was_held);
        bool process_screenshot_shortcut(const keyboard_packet_t &packet, bool was_held, uint64_t now);
        bool process_ime_shortcut(keyboard_packet_t &packet, uint64_t now);

    public:
        bool physical = false;
        bool listening = false;
        keyboard_lease_t focus;

        void seed(uint32_t key, bool down, bool physical_key = true);
        void set_physical_mode(bool enabled);
        uint64_t get_physical_epoch() const;
        std::optional<bool> synchronize_mode(bool runtime_physical);
        void reset_synchronized_mode();
        bool is_active(uint64_t now) const;
        bool consume_body_reset_request();
        bool consume_desktop_request();
        screenshot_target_t consume_screenshot_request(uint64_t now);
        void reset_delivered_key();
        void reset_transient_key_state();
        bool is_key_captured(uint32_t key) const;
        void forget_passed_key(uint32_t key);
        bool is_key_delivered(uint32_t key) const;
        bool should_deliver_key(const keyboard_packet_t &packet);
        bool filter(keyboard_packet_t packet, uint64_t now, bool (*offer)(void *, const keyboard_packet_t &), void *context);
};