#include "english_ime.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/serialization/protocol_key.h"
#include <exception>
#include <utility>

void english_ime::process_input(easyvr::input_event_t &event)
{
    auto event_type = easyvr::parse_event_type_key(event.event_type);

    if(event_type == easyvr::event_type_key_t::key_up)
    {
        if(event.key.empty())
        {
            event.handled = true;
            return;
        }

        auto found = key_state_map.find(event.key);
        event.handled = (found != key_state_map.end()) && found->second.consumed;

        if(found != key_state_map.end())
        {
            key_state_map.erase(found);
        }

        return;
    }

    if(event_type != easyvr::event_type_key_t::key_down)
    {
        return;
    }

    auto key = easyvr::parse_keyboard_key(event.key);
    bool can_commit = ((!event.ctrl && !event.alt) && !event.meta) && (!event.text.empty() || (key == easyvr::keyboard_key_t::space));

    if(event.key.empty())
    {
        event.handled = true;

        if(can_commit)
        {
            commit_text(event.text);
        }

        return;
    }

    auto found = key_state_map.try_emplace(event.key, key_state_t{event, can_commit}).first;
    event.handled = found->second.consumed;

    if(event.handled && can_commit)
    {
        commit_text(event.text.empty() ? U" " : event.text);
    }
}

void english_ime::process_drain()
{
    auto key_state_table = std::move(key_state_map);
    key_state_map.clear();
    std::exception_ptr error;

    for(const auto &[key, key_state] : key_state_table)
    {
        if(!key_state.consumed)
        {
            auto event = key_state.event;
            event.event_type = easyvr::get_event_type_key(easyvr::event_type_key_t::key_up);
            event.text.clear();
            event.shift = false;
            event.ctrl = false;
            event.alt = false;
            event.meta = false;
            event.handled = false;

            try
            {
                send_event(event);
            }
            catch(...)
            {
                if(!error)
                {
                    error = std::current_exception();
                }
            }
        }
    }

    if(error)
    {
        std::rethrow_exception(error);
    }
}