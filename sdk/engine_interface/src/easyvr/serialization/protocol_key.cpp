#include "protocol_key.h"
#include <magic_enum/magic_enum.hpp>
#include <string_view>

using namespace std;

namespace easyvr
{
    static_assert(magic_enum::enum_count<request_key_t>() == 12u);

    string_view get_request_key(request_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<response_key_t>() == 7u);

    string_view get_response_key(response_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<common_key_t>() == 65u);

    string_view get_common_key(common_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<operation_key_t>() == 18u);

    string_view get_operation_key(operation_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<message_type_key_t>() == 8u);

    string_view get_message_type_key(message_type_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<event_type_key_t>() == 10u);

    string_view get_event_type_key(event_type_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<provider_role_key_t>() == 2u);

    string_view get_provider_role_key(provider_role_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<reference_type_key_t>() == 7u);

    string_view get_reference_type_key(reference_type_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<setting_key_t>() == 2u);

    string_view get_setting_key(setting_key_t value)
    {
        return magic_enum::enum_name(value);
    }
}