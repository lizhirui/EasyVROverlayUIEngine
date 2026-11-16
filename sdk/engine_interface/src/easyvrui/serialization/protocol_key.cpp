#include "protocol_key.h"
#include <magic_enum/magic_enum.hpp>
#include <optional>
#include <string_view>

using namespace std;

namespace easyvrui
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

    static_assert(magic_enum::enum_count<common_key_t>() == 82u);

    string_view get_common_key(common_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    static_assert(magic_enum::enum_count<operation_key_t>() == 20u);

    string_view get_operation_key(operation_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    optional<operation_key_t> parse_operation_key(string_view value)
    {
        return magic_enum::enum_cast<operation_key_t>(value);
    }

    static_assert(magic_enum::enum_count<message_type_key_t>() == 8u);

    string_view get_message_type_key(message_type_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    optional<message_type_key_t> parse_message_type_key(string_view value)
    {
        return magic_enum::enum_cast<message_type_key_t>(value);
    }

    static_assert(magic_enum::enum_count<event_type_key_t>() == 13u);

    string_view get_event_type_key(event_type_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    optional<event_type_key_t> parse_event_type_key(string_view value)
    {
        return magic_enum::enum_cast<event_type_key_t>(value);
    }

    static_assert(magic_enum::enum_count<provider_role_key_t>() == 2u);

    string_view get_provider_role_key(provider_role_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    optional<provider_role_key_t> parse_provider_role_key(string_view value)
    {
        return magic_enum::enum_cast<provider_role_key_t>(value);
    }

    static_assert(magic_enum::enum_count<reference_type_key_t>() == 5u);

    string_view get_reference_type_key(reference_type_key_t value)
    {
        return magic_enum::enum_name(value);
    }

    optional<reference_type_key_t> parse_reference_type_key(string_view value)
    {
        return magic_enum::enum_cast<reference_type_key_t>(value);
    }

    static_assert(magic_enum::enum_count<setting_key_t>() == 2u);

    string_view get_setting_key(setting_key_t value)
    {
        return magic_enum::enum_name(value);
    }
}