#include "error_encode.h"
#include "common/protocol_key.h"
#include "common/error.h"
#include "localization/error_language.h"
#include <json.hpp>
#include <exception>
#include <source_location>
#include <string>
#include <vector>

using namespace std;
using nlohmann::json;

json encode_error_diagnostic(const error_diagnostic &diagnostic)
{
    return json{{get_common_key(common_key_t::file), diagnostic.get_file()}, {get_common_key(common_key_t::line), diagnostic.get_line()}, {get_common_key(common_key_t::column), diagnostic.get_column()}, {get_common_key(common_key_t::function), diagnostic.get_function()}, {get_common_key(common_key_t::condition), diagnostic.get_condition()}};
}

json encode_error_payload(const exception &error, const source_location &location)
{
    auto typed = dynamic_cast<const engine_error *>(&error);
    auto key = typed ? typed->get_key() : error_key_t::unknown;
    auto diagnostic = get_error_diagnostic(error, location);
    return json{{get_common_key(common_key_t::language_key), get_language_key(key)}, {get_common_key(common_key_t::message), get_localized_error_message(error, location)}, {get_common_key(common_key_t::argument_list), typed ? typed->get_argument_list() : vector<string>{}}, {get_common_key(common_key_t::diagnostic), encode_error_diagnostic(diagnostic)}};
}