#include "keyboard_policy.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

using namespace std;

bool keyboard_lease_t::is_same_input_context(const keyboard_lease_t &other) const
{
    return (window_id == other.window_id) && (epoch == other.epoch);
}

bool keyboard_packet_t::is_ime_status() const
{
    static constexpr uint32_t IME_MODE_KEY_FIRST = 0x15u;
    static constexpr uint32_t IME_MODE_KEY_LAST = 0x1au;
    return (scan == 0u) && ((key >= IME_MODE_KEY_FIRST) && (key <= IME_MODE_KEY_LAST));
}

bool keyboard_packet_t::is_expired(uint64_t now) const
{
    static constexpr uint64_t STALE_PACKET_MILLISECOND = 500u;
    return (now >= captured) && ((now - captured) > STALE_PACKET_MILLISECOND);
}

bool keyboard_packet_t::is_deliverable(const keyboard_lease_t &focus, bool physical_mode, uint64_t now) const
{
    return (physical_mode && owner.is_same_input_context(focus)) && (!down || !is_expired(now));
}

void keyboard_policy::seed(uint32_t key, bool down, bool physical_key)
{
    if(static_cast<size_t>(key) < passed.size())
    {
        down = down && physical_key;
        passed[key] = down;
        held[key] = down;

        if(down && ((key == KEYBOARD_KEY_CONTROL) || ((key == KEYBOARD_KEY_LEFT_CONTROL) || (key == KEYBOARD_KEY_RIGHT_CONTROL))))
        {
            ime_ctrl_down = true;
            ime_shortcut_blocked = true;
        }

        if(down && ((key == KEYBOARD_KEY_SHIFT) || ((key == KEYBOARD_KEY_LEFT_SHIFT) || (key == KEYBOARD_KEY_RIGHT_SHIFT))))
        {
            ime_shift_down = true;
            ime_shortcut_blocked = true;
        }

        if(down && ((key == KEYBOARD_KEY_ALT) || ((key == KEYBOARD_KEY_LEFT_ALT) || (key == KEYBOARD_KEY_RIGHT_ALT))))
        {
            ime_alt_down = true;
            ime_shortcut_blocked = true;
        }
    }
}

bool keyboard_policy::is_active(uint64_t now) const
{
    return ((physical && listening) && (focus.window_id != 0u)) && (focus.deadline > now);
}

void keyboard_policy::set_physical_mode(bool enabled)
{
    if(physical == enabled)
    {
        return;
    }

    physical = enabled;
    alt_tap_candidate = false;
    physical_epoch++;
    focus.epoch++;
    ime_shortcut_language.reset();
    ime_shortcut_blocked = true;
    screenshot_requested = false;
    screenshot_owner = {};
}

uint64_t keyboard_policy::get_physical_epoch() const
{
    return physical_epoch;
}

optional<bool> keyboard_policy::synchronize_mode(bool runtime_physical)
{
    if(pending_physical)
    {
        if(runtime_physical != (*pending_physical))
        {
            return {};
        }

        pending_physical.reset();
    }
    else if((runtime_physical != acknowledged_physical) && (physical != runtime_physical))
    {
        set_physical_mode(runtime_physical);
    }

    acknowledged_physical = runtime_physical;

    if(physical != runtime_physical)
    {
        pending_physical = physical;
        return physical;
    }

    return {};
}

bool keyboard_policy::consume_body_reset_request()
{
    return exchange(body_reset_requested, false);
}

bool keyboard_policy::consume_desktop_request()
{
    return exchange(desktop_requested, false);
}

bool keyboard_policy::consume_screenshot_request(uint64_t now)
{
    bool requested = exchange(screenshot_requested, false);
    return (requested && (screenshot_owner.deadline > now)) && (is_active(now) && screenshot_owner.is_same_input_context(focus));
}

bool keyboard_policy::process_screenshot_shortcut(const keyboard_packet_t &packet, bool was_held, uint64_t now)
{
    if(packet.key != KEYBOARD_KEY_PRINT_SCREEN)
    {
        return false;
    }

    if(shortcut_down[packet.key])
    {
        if(!packet.down)
        {
            shortcut_down[packet.key] = false;
        }

        return true;
    }

    if((!is_active(now) || !packet.down) || ((was_held || packet.repeat) || passed[packet.key]))
    {
        return false;
    }

    screenshot_requested = true;
    screenshot_owner = focus;
    shortcut_down[packet.key] = true;
    return true;
}

optional<keyboard_policy::modifier_group_t> keyboard_policy::get_modifier_group(uint32_t key)
{
    if(((key == KEYBOARD_KEY_SHIFT) || (key == KEYBOARD_KEY_LEFT_SHIFT)) || (key == KEYBOARD_KEY_RIGHT_SHIFT))
    {
        return modifier_group_t::shift;
    }

    if(((key == KEYBOARD_KEY_CONTROL) || (key == KEYBOARD_KEY_LEFT_CONTROL)) || (key == KEYBOARD_KEY_RIGHT_CONTROL))
    {
        return modifier_group_t::control;
    }

    if(((key == KEYBOARD_KEY_ALT) || (key == KEYBOARD_KEY_LEFT_ALT)) || (key == KEYBOARD_KEY_RIGHT_ALT))
    {
        return modifier_group_t::alt;
    }

    if((key == KEYBOARD_KEY_LEFT_META) || (key == KEYBOARD_KEY_RIGHT_META))
    {
        return modifier_group_t::meta;
    }

    return {};
}

void keyboard_policy::reset_delivered_key()
{
    delivered_key.fill(false);
    delivered_modifier_count.fill(0u);
}

bool keyboard_policy::is_key_delivered(uint32_t key) const
{
    auto group = get_modifier_group(key);

    if(group)
    {
        return delivered_modifier_count[static_cast<size_t>(*group)] != 0u;
    }

    return (static_cast<size_t>(key) < delivered_key.size()) && delivered_key[key];
}

bool keyboard_policy::should_deliver_key(const keyboard_packet_t &packet)
{
    auto group = get_modifier_group(packet.key);

    if(!group)
    {
        delivered_key[packet.key] = packet.down;
        return true;
    }

    size_t &count = delivered_modifier_count[static_cast<size_t>(*group)];

    if(packet.down)
    {
        if(delivered_key[packet.key])
        {
            return false;
        }

        delivered_key[packet.key] = true;
        count++;
        return count == 1u;
    }

    if(!delivered_key[packet.key])
    {
        return false;
    }

    delivered_key[packet.key] = false;
    count--;
    return count == 0u;
}

bool keyboard_policy::is_ime_shortcut_key(uint32_t key)
{
    return (((key == KEYBOARD_KEY_CONTROL) || ((key == KEYBOARD_KEY_LEFT_CONTROL) || (key == KEYBOARD_KEY_RIGHT_CONTROL))) || ((key == KEYBOARD_KEY_SHIFT) || ((key == KEYBOARD_KEY_LEFT_SHIFT) || (key == KEYBOARD_KEY_RIGHT_SHIFT)))) || ((key == KEYBOARD_KEY_ALT) || ((key == KEYBOARD_KEY_LEFT_ALT) || (key == KEYBOARD_KEY_RIGHT_ALT)));
}

bool keyboard_policy::process_global_shortcut(const keyboard_packet_t &packet, bool was_held)
{
    bool pause_key = packet.key == KEYBOARD_KEY_PHYSICAL_MODE_SHORTCUT;

    if(!pause_key && (packet.key != KEYBOARD_KEY_CONTROL_BREAK))
    {
        return false;
    }

    if(shortcut_down[packet.key])
    {
        if(!packet.down)
        {
            shortcut_down[packet.key] = false;
        }

        return true;
    }

    if((((!packet.down || packet.repeat) || was_held) || passed[packet.key]) || (packet.shift || packet.win))
    {
        return false;
    }

    if(packet.ctrl && packet.alt)
    {
        body_reset_requested = true;
    }
    else if(packet.ctrl && !packet.alt)
    {
        desktop_requested = true;
    }
    else if(((pause_key && listening) && !packet.ctrl) && !packet.alt)
    {
        set_physical_mode(!physical);
    }
    else
    {
        return false;
    }

    shortcut_down[packet.key] = true;
    return true;
}

bool keyboard_policy::process_ime_shortcut(keyboard_packet_t &packet, uint64_t now)
{
    bool was_held = (ime_ctrl_down || ime_shift_down) || ime_alt_down;
    bool modifier = is_ime_shortcut_key(packet.key);
    held[packet.key] = packet.down;
    ime_ctrl_down = packet.ctrl;
    ime_shift_down = packet.shift;
    ime_alt_down = packet.alt;
    bool modifier_held = (ime_ctrl_down || ime_shift_down) || ime_alt_down;
    bool eligible = is_active(now);

    if(!was_held && modifier_held)
    {
        ime_shortcut_owner = focus;
        ime_shortcut_language.reset();
        ime_shortcut_blocked = ((!eligible || !modifier) || (!packet.down || packet.repeat)) || (packet.alt_gr || packet.win);

        for(size_t key = 0u;key < held.size();key++)
        {
            uint32_t code = static_cast<uint32_t>(key);

            if(held[key] && !is_ime_shortcut_key(code))
            {
                ime_shortcut_blocked = true;
                break;
            }
        }
    }

    bool invalid_modifier = (packet.win || packet.alt_gr) || ((ime_ctrl_down && ime_alt_down) && ime_shift_down);

    if(((was_held || modifier_held) && ((!eligible || !modifier) || invalid_modifier)) || !ime_shortcut_owner.is_same_input_context(focus))
    {
        ime_shortcut_blocked = true;
    }

    if(modifier_held)
    {
        if((ime_shift_down && (ime_ctrl_down != ime_alt_down)) && !ime_shortcut_blocked)
        {
            if(ime_shortcut_language && ((*ime_shortcut_language) != ime_alt_down))
            {
                ime_shortcut_blocked = true;
            }
            else
            {
                ime_shortcut_language = ime_alt_down;
            }
        }

        return false;
    }

    bool requested = ((was_held && ime_shortcut_language.has_value()) && !ime_shortcut_blocked) && (modifier && !packet.down);

    if(requested)
    {
        packet.owner = ime_shortcut_owner;
        packet.ime_switch = true;
        packet.language_switch = *ime_shortcut_language;
    }

    ime_shortcut_owner = {};
    ime_shortcut_language.reset();
    ime_shortcut_blocked = false;
    return requested;
}

bool keyboard_policy::filter(keyboard_packet_t packet, uint64_t now, bool (*offer)(void *, const keyboard_packet_t &), void *context)
{
    packet.captured = now;

    if((static_cast<size_t>(packet.key) >= passed.size()) || packet.is_ime_status())
    {
        return false;
    }

    bool was_held = held[packet.key];
    bool alt_key = get_modifier_group(packet.key) == modifier_group_t::alt;

    if((packet.down && alt_key) && !ime_alt_down)
    {
        alt_tap_candidate = ((!packet.repeat && !packet.shift) && (!packet.ctrl && !packet.win)) && ranges::none_of(held, [](bool down)
        {
            return down;
        });
    }
    else if((packet.down && ime_alt_down) && (!alt_key || !was_held))
    {
        alt_tap_candidate = false;
    }

    packet.alt_tap = ((!packet.down && alt_key) && alt_tap_candidate) && ((!packet.alt && !packet.shift) && (!packet.ctrl && !packet.win));

    if(process_ime_shortcut(packet, now))
    {
        bool suppressed = captured[packet.key].window_id != 0u;
        bool released = true;

        if(suppressed)
        {
            auto release = packet;
            release.owner = captured[packet.key];
            release.ime_switch = false;
            release.language_switch = false;
            released = offer(context, release);
        }

        if(!released || !offer(context, packet))
        {
            set_physical_mode(false);
        }

        captured[packet.key] = {};
        passed[packet.key] = false;
        return suppressed;
    }

    if(process_screenshot_shortcut(packet, was_held, now) || process_global_shortcut(packet, was_held))
    {
        return true;
    }

    auto &original = captured[packet.key];

    if(original.window_id != 0u)
    {
        packet.owner = original;

        if(!packet.down || (is_active(now) && original.is_same_input_context(focus)))
        {
            if(!offer(context, packet))
            {
                set_physical_mode(false);
            }
        }

        if(!packet.down)
        {
            original = keyboard_lease_t{};
        }

        return true;
    }

    if((packet.down && is_active(now)) && !passed[packet.key])
    {
        packet.owner = focus;

        if(offer(context, packet))
        {
            if(packet.down)
            {
                original = focus;
            }

            return true;
        }

        set_physical_mode(false);
    }

    passed[packet.key] = packet.down;
    return false;
}