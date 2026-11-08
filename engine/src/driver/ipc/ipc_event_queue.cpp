#include "ipc_event_queue.h"
#include "common/protocol_key.h"
#include <utility>
#include <string>

using namespace std;

void ipc_event_queue::clear_queue()
{
    message_list.clear();
    pending_update_map.clear();
    pointer_button_state_map.clear();
}

bool ipc_event_queue::is_empty() const
{
    return message_list.empty();
}

void ipc_event_queue::enqueue_message(nlohmann::json message)
{
    string type = message.value(get_common_key(common_key_t::message_type), string{});
    string event_type = (type == get_message_type_key(message_type_key_t::event)) ? message.at(get_common_key(common_key_t::event_type)).get<string>() : string{};
    string stream;
    bool replaceable = event_type == get_event_type_key(event_type_key_t::tracking);

    if(event_type == get_event_type_key(event_type_key_t::pointer))
    {
        string hand = message.at(get_common_key(common_key_t::hand)).get<string>();

        if(message.value(get_common_key(common_key_t::lost), false))
        {
            pointer_button_state_map.erase(hand);
        }
        else
        {
            auto button = get_controller_button_state(message);
            auto previous = pointer_button_state_map.find(hand);
            bool edge = (previous == pointer_button_state_map.end()) ? (button != controller_button_state_t{}) : (previous->second != button);
            pointer_button_state_map[hand] = button;
            replaceable = !edge;
            stream = "pointer:" + hand;
        }
    }
    else if(replaceable)
    {
        stream = event_type;
    }

    if(replaceable)
    {
        auto previous = pending_update_map.find(stream);

        if(previous != pending_update_map.end())
        {
            message_list.erase(previous->second);
        }

        message_list.push_back(move(message));
        auto last = message_list.end();
        last--;
        pending_update_map[stream] = last;
    }
    else
    {
        pending_update_map.clear();
        message_list.push_back(move(message));
    }
}

nlohmann::json ipc_event_queue::take_front_message()
{
    auto first = message_list.begin();

    for(auto iterator = pending_update_map.begin();iterator != pending_update_map.end();)
    {
        if(iterator->second == first)
        {
            iterator = pending_update_map.erase(iterator);
        }
        else
        {
            iterator++;
        }
    }

    auto result = move(*first);
    message_list.pop_front();
    return result;
}