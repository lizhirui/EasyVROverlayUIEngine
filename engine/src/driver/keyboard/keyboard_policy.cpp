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

bool keyboard_packet_t::is_expired(uint64_t now) const
{
    static constexpr uint64_t STALE_PACKET_MILLISECOND = 500u;
    return (now >= captured) && ((now - captured) > STALE_PACKET_MILLISECOND);
}

void keyboard_policy::seed(uint32_t key, bool down)
{
    if(static_cast<size_t>(key) < passed.size())
    {
        passed[key] = down;
    }
}

bool keyboard_policy::is_active(uint64_t now) const
{
    return ((physical && listening) && (focus.window_id != 0u)) && (focus.deadline > now);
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
        physical = runtime_physical;
        focus.epoch++;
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

bool keyboard_policy::filter(keyboard_packet_t packet, uint64_t now, bool (*offer)(void *, const keyboard_packet_t &), void *context)
{
    packet.captured = now;

    if(static_cast<size_t>(packet.key) >= passed.size())
    {
        return false;
    }

    if((packet.key == PHYSICAL_MODE_SHORTCUT_KEY) && pause_down)
    {
        if(!packet.down)
        {
            pause_down = false;
        }

        return true;
    }

    if(body_reset_key && (packet.key == (*body_reset_key)))
    {
        if(!packet.down)
        {
            body_reset_key.reset();
        }

        return true;
    }

    bool body_shortcut_key = (packet.key == PHYSICAL_MODE_SHORTCUT_KEY) || (packet.key == CONTROL_BREAK_KEY);
    bool body_shortcut_modifier = (packet.ctrl && !packet.shift) && (!packet.alt && !packet.win);

    if((body_shortcut_key && body_shortcut_modifier) && ((packet.down && !packet.repeat) && !passed[packet.key]))
    {
        body_reset_key = packet.key;
        body_reset_requested = true;
        return true;
    }

    if(((((((((packet.key == PHYSICAL_MODE_SHORTCUT_KEY) && listening) && packet.down) && !packet.repeat) && !passed[packet.key]) && !packet.ctrl) && !packet.shift) && !packet.alt) && !packet.win)
    {
        physical = !physical;
        focus.epoch++;
        pause_down = true;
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
                physical = false;
                focus.epoch++;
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

        physical = false;
        focus.epoch++;
    }

    passed[packet.key] = packet.down;
    return false;
}