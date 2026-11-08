#include "error.h"
#include <magic_enum/magic_enum.hpp>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std;

template <>
struct magic_enum::customize::enum_range<error_key_t>
{
    static constexpr int32_t min = 0;
    static constexpr int32_t max = static_cast<int32_t>(error_key_t::count) - int32_t{1};
};

static_assert(magic_enum::enum_count<error_key_t>() == static_cast<size_t>(error_key_t::count));

string_view get_language_key(error_key_t key)
{
    auto name = magic_enum::enum_name(key);
    return name.empty() ? magic_enum::enum_name(error_key_t::unknown) : name;
}

engine_error::engine_error(error_key_t key, vector<string> argument_list, const source_location &location, string_view condition) : runtime_error(error_diagnostic(location, condition).get_message(get_language_key(key))), error_diagnostic(location, condition), key(key), argument_list(move(argument_list))
{
}

error_key_t engine_error::get_key() const
{
    return key;
}

const vector<string> &engine_error::get_argument_list() const
{
    return argument_list;
}

void fail(error_key_t key, const source_location &location, string_view expression)
{
    throw engine_error(key, {}, location, expression);
}

void require_condition(bool condition, string_view expression, error_key_t key, const source_location &location)
{
    if(!condition)
    {
        fail(key, location, expression);
    }
}

void fail(error_key_t key, string argument, const source_location &location, string_view expression)
{
    throw engine_error(key, vector<string>{move(argument)}, location, expression);
}

void require_condition(bool condition, string_view expression, error_key_t key, string argument, const source_location &location)
{
    if(!condition)
    {
        fail(key, move(argument), location, expression);
    }
}

void fail(error_key_t key, vector<string> argument_list, const source_location &location, string_view expression)
{
    throw engine_error(key, move(argument_list), location, expression);
}

void require_condition(bool condition, string_view expression, error_key_t key, vector<string> argument_list, const source_location &location)
{
    if(!condition)
    {
        fail(key, move(argument_list), location, expression);
    }
}