#pragma once

#include "input_provider.h"
#include "easyvrui/serialization/wire_value.h"
#include "serialization/wire_value.h"

namespace easyvrui
{
    class input_provider::wire
    {
        public:
            static json get_wire_event(const input_event_t &event, json wire_event);
            static bool dispatch_event(const json &message, event_type_key_t type);
            static bool dispatch_message(const json &message);
            static void send_event(input_provider &provider, json event);
    };
}