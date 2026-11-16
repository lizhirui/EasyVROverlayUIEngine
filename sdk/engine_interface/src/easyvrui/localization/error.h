#pragma once

#include "common/error_diagnostic.h"
#include "engine_interface_api.h"
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace easyvrui
{
    using std::invalid_argument;
    using std::move;
    using std::runtime_error;
    using std::source_location;
    using std::string;
    using std::string_view;
    using std::vector;

    enum class language_key_t
    {
        unknown,
        service_disconnected,
        operation_failed,
        invalid_utf32_scalar,
        winsock_initialization_failed,
        service_connection_failed,
        invalid_frame_length,
        json_object_required,
        invalid_outgoing_frame_size,
        socket_wait_failed,
        accepted_connection_configuration_failed,
        service_connection_cancelled,
        service_identity_mismatch,
        tls_operation_failed,
        authentication_failed,
        invalid_session,
        heartbeat_timeout,
        remote_service_unavailable,
        service_startup_timeout,
        executable_location_failed,
        native_service_required,
        native_service_start_failed,
        count
    };

    ENGINE_INTERFACE_API string_view get_language_key(language_key_t key);
    ENGINE_INTERFACE_API string get_localized_error(language_key_t key, const vector<string> &argument_list = {});
    ENGINE_INTERFACE_API void select_error_language(const string &language);
    ENGINE_INTERFACE_API string get_error_language();

    template <typename base_type>
    class localized_exception : public error_diagnostic, public base_type
    {
        private:
            language_key_t key;
            vector<string> argument_list;

        public:
            localized_exception(language_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current(), string_view expression = {}) : error_diagnostic(location, expression), base_type(error_diagnostic::get_message(easyvrui::get_language_key(key), get_localized_error(key, argument_list))), key(key), argument_list(move(argument_list))
            {
            }

            language_key_t get_language_key() const
            {
                return key;
            }

            const vector<string> &get_argument_list() const
            {
                return argument_list;
            }
    };

    using localized_invalid_argument = localized_exception<invalid_argument>;
    using localized_runtime_error = localized_exception<runtime_error>;
    ENGINE_INTERFACE_API void require_transport_condition(bool condition, string_view expression, language_key_t key, vector<string> argument_list = {}, const source_location &location = source_location::current());
}

#undef REQUIRE_TRANSPORT
#define REQUIRE_TRANSPORT(condition, ...) require_transport_condition((condition), #condition __VA_OPT__(, ) __VA_ARGS__)