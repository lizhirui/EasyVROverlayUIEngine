#include "ipc_event_queue.h"
#include "common/protocol_key.h"
#include <utility>
#include <optional>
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

size_t ipc_event_queue::get_message_count() const
{
    return message_list.size();
}

void ipc_event_queue::enqueue_message(nlohmann::json message)
{
    auto type = parse_message_type_key(message.value(get_common_key(common_key_t::message_type), string{}));
    auto event_type = (type == message_type_key_t::event) ? parse_event_type_key(message.at(get_common_key(common_key_t::event_type)).get<string>()) : nullopt;
    string stream;
    bool replaceable = event_type == event_type_key_t::tracking;

    if(event_type == event_type_key_t::pointer)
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
            replaceable = !edge && (message.value("scroll", 0) == 0);
            stream = "pointer:" + hand;
        }
    }
    else if(replaceable)
    {
        stream = get_event_type_key(event_type_key_t::tracking);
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