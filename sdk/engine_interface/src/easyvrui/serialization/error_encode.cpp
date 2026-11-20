#include "error_encode.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/serialization/protocol_key.h"
#include "common/error.h"
#include "localization/error.h"
#include "localization/request_error.h"
#include <json.hpp>
#include <cstdint>
#include <exception>
#include <source_location>
#include <string>
#include <vector>

namespace easyvrui
{
    using namespace std;
    using nlohmann::json;

    json encode_error_diagnostic(const error_diagnostic &diagnostic)
    {
        return json{{get_common_key(common_key_t::file), diagnostic.get_file()}, {get_common_key(common_key_t::line), diagnostic.get_line()}, {get_common_key(common_key_t::column), diagnostic.get_column()}, {get_common_key(common_key_t::function), diagnostic.get_function()}, {get_common_key(common_key_t::condition), diagnostic.get_condition()}};
    }

    error_diagnostic decode_error_diagnostic(const json &value, const source_location &location)
    {
        if(!value.is_object() || !value.contains(get_common_key(common_key_t::file)))
        {
            return error_diagnostic(location);
        }

        return error_diagnostic(value.at(get_common_key(common_key_t::file)).get<string>(), value.value(get_common_key(common_key_t::line), uint64_t{0u}), value.value(get_common_key(common_key_t::column), uint64_t{0u}), value.value(get_common_key(common_key_t::function), string{}), value.value(get_common_key(common_key_t::condition), string{}));
    }

    json encode_error_payload(const exception &error, const source_location &location)
    {
        string key = string(get_language_key(error_key_t::unknown));
        vector<string> argument_list;

        if(auto typed = dynamic_cast<const engine_error *>(&error))
        {
            key = get_language_key(typed->get_key());
            argument_list = typed->get_argument_list();
        }
        else if(auto request = dynamic_cast<const request_error *>(&error))
        {
            key = request->get_language_key();
            argument_list = request->get_argument_list();
        }
        else if(auto runtime = dynamic_cast<const localized_runtime_error *>(&error))
        {
            key = get_language_key(runtime->get_language_key());
            argument_list = runtime->get_argument_list();
        }
        else if(auto argument = dynamic_cast<const localized_invalid_argument *>(&error))
        {
            key = get_language_key(argument->get_language_key());
            argument_list = argument->get_argument_list();
        }

        auto diagnostic = get_error_diagnostic(error, location);
        return json{{get_common_key(common_key_t::language_key), key}, {get_common_key(common_key_t::message), get_error_message(error, location)}, {get_common_key(common_key_t::argument_list), argument_list}, {get_common_key(common_key_t::diagnostic), encode_error_diagnostic(diagnostic)}};
    }
}