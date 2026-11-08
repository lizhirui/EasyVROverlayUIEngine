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
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    bool win = false;
    bool alt_gr = false;
    bool caps_lock = false;
    bool num_lock = false;

    bool is_expired(uint64_t now) const;
};

class keyboard_policy
{
    private:
        static constexpr uint32_t PHYSICAL_MODE_SHORTCUT_KEY = 0x13u;
        static constexpr uint32_t CONTROL_BREAK_KEY = 0x03u;
        static constexpr size_t KEYBOARD_KEY_COUNT = 256u;
        array<keyboard_lease_t, KEYBOARD_KEY_COUNT> captured;
        array<bool, KEYBOARD_KEY_COUNT> passed{};
        bool pause_down = false;
        bool acknowledged_physical = false;
        std::optional<bool> pending_physical;
        std::optional<uint32_t> body_reset_key;
        bool body_reset_requested = false;

    public:
        bool physical = false;
        bool listening = false;
        keyboard_lease_t focus;

        void seed(uint32_t key, bool down);
        std::optional<bool> synchronize_mode(bool runtime_physical);
        bool is_active(uint64_t now) const;
        bool consume_body_reset_request();
        bool filter(keyboard_packet_t packet, uint64_t now, bool (*offer)(void *, const keyboard_packet_t &), void *context);
};