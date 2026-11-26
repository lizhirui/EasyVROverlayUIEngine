#pragma once

#include "common/value.h"
#include <list>
#include <string>
#include <unordered_map>

class ipc_event_queue
{
    private:
        std::list<nlohmann::json> message_list;
        std::unordered_map<std::string, std::list<nlohmann::json>::iterator> pending_update_map;
        std::unordered_map<std::string, controller_button_state_t> pointer_button_state_map;

    public:
        void clear_queue();
        bool is_empty() const;
        std::size_t get_message_count() const;
        void enqueue_message(nlohmann::json message);
        nlohmann::json take_front_message();
};