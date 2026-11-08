#include "english_ime.h"
#include "easyvr/serialization/protocol_key.h"

void english_ime::process_input(easyvr::input_event_t &event)
{
    if(event.event_type == easyvr::get_event_type_key(easyvr::event_type_key_t::key_up))
    {
        auto found = key_consumption_map.find(event.key);
        event.handled = (found != key_consumption_map.end()) && found->second;

        if(found != key_consumption_map.end())
        {
            key_consumption_map.erase(found);
        }

        return;
    }

    if(event.event_type != easyvr::get_event_type_key(easyvr::event_type_key_t::key_down))
    {
        return;
    }

    bool can_commit = ((!event.ctrl && !event.alt) && !event.meta) && (!event.text.empty() || (event.key == SPACE_KEY));
    auto found = key_consumption_map.try_emplace(event.key, can_commit).first;
    event.handled = found->second;

    if(event.handled && can_commit)
    {
        commit_text(event.text.empty() ? U" " : event.text);
    }
}

void english_ime::process_drain()
{
    key_consumption_map.clear();
}