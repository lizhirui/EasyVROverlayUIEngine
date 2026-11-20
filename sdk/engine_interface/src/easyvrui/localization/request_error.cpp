#include "request_error.h"
#include "easyvrui/localization/require.h"
#include "error.h"
#include "language_pack.h"
#include <utility>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace easyvrui
{
    using namespace std;

    request_error::request_error(string language_key, string message, vector<string> argument_list, error_diagnostic diagnostic) : error_diagnostic(move(diagnostic)), runtime_error(message.empty() ? error_diagnostic::get_message(language_key, language_pack::get_current().get_message(language_key, argument_list)) : message), language_key(move(language_key)), argument_list(move(argument_list))
    {
    }

    const string &request_error::get_language_key() const
    {
        return language_key;
    }

    const vector<string> &request_error::get_argument_list() const
    {
        return argument_list;
    }

    void require_transport_condition(bool condition, string_view expression, language_key_t key, vector<string> argument_list, const source_location &location)
    {
        if(!condition)
        {
            throw localized_runtime_error(key, move(argument_list), location, expression);
        }
    }
}