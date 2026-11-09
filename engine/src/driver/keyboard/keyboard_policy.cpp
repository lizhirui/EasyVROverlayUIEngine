#include "keyboard_policy.h"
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

void keyboard_policy::seed(uint32_t key, bool down, bool physical_key)
{
    if(static_cast<size_t>(key) < passed.size())
    {
        down = down && physical_key;
        passed[key] = down;
        held[key] = down;

        if(down && ((key == CONTROL_KEY) || ((key == LEFT_CONTROL_KEY) || (key == RIGHT_CONTROL_KEY))))
        {
            ime_ctrl_down = true;
            ime_shortcut_blocked = true;
        }

        if(down && ((key == SHIFT_KEY) || ((key == LEFT_SHIFT_KEY) || (key == RIGHT_SHIFT_KEY))))
        {
            ime_shift_down = true;
            ime_shortcut_blocked = true;
        }

        if(down && ((key == ALT_KEY) || ((key == LEFT_ALT_KEY) || (key == RIGHT_ALT_KEY))))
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
    physical_epoch++;
    focus.epoch++;
    ime_shortcut_language.reset();
    ime_shortcut_blocked = true;

    if(!enabled)
    {
        body_reset_requested = false;
        desktop_requested = false;
    }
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

bool keyboard_policy::is_ime_shortcut_key(uint32_t key)
{
    return (((key == CONTROL_KEY) || ((key == LEFT_CONTROL_KEY) || (key == RIGHT_CONTROL_KEY))) || ((key == SHIFT_KEY) || ((key == LEFT_SHIFT_KEY) || (key == RIGHT_SHIFT_KEY)))) || ((key == ALT_KEY) || ((key == LEFT_ALT_KEY) || (key == RIGHT_ALT_KEY)));
}

bool keyboard_policy::process_global_shortcut(const keyboard_packet_t &packet, bool was_held)
{
    bool pause_key = packet.key == PHYSICAL_MODE_SHORTCUT_KEY;

    if(!pause_key && (packet.key != CONTROL_BREAK_KEY))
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

    if((physical && listening) && (packet.ctrl && packet.alt))
    {
        body_reset_requested = true;
    }
    else if((physical && listening) && (packet.ctrl && !packet.alt))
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

    if(process_global_shortcut(packet, was_held))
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