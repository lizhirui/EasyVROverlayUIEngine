#include "error.h"
#include "easyvrui/common/require.h"
#include "localization/language_pack.h"
#include <magic_enum/magic_enum.hpp>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <source_location>

template <>
struct magic_enum::customize::enum_range<easyvrui::error_key_t>
{
    static constexpr int32_t min = 0;
    static constexpr int32_t max = static_cast<int32_t>(easyvrui::error_key_t::administrator_privilege_required);
};

static_assert(magic_enum::enum_count<easyvrui::error_key_t>() == (static_cast<size_t>(easyvrui::error_key_t::administrator_privilege_required) + size_t{1u}));

namespace easyvrui
{
    using namespace std;

    string_view get_language_key(error_key_t key)
    {
        auto name = magic_enum::enum_name(key);
        return name.empty() ? magic_enum::enum_name(error_key_t::unknown) : name;
    }

    engine_error::engine_error(error_key_t key, vector<string> argument_list, const source_location &location, string_view condition, bool localize) : error_diagnostic(location, condition), runtime_error(error_diagnostic::get_message(get_language_key(key), (localize ? language_pack::get_current().get_message(string(get_language_key(key)), argument_list) : string{}))), key(key), argument_list(move(argument_list))
    {
    }

    engine_error::engine_error(error_key_t key, vector<string> argument_list, const source_location &location, string_view condition) : engine_error(key, move(argument_list), location, condition, true)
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

    void fail(error_key_t key, const source_location &location, string_view condition)
    {
        fail(key, vector<string>{}, location, condition);
    }

    void require_condition(bool condition, string_view expression, error_key_t key, const source_location &location)
    {
        if(!condition)
        {
            fail(key, location, expression);
        }
    }

    void fail(error_key_t key, string argument, const source_location &location, string_view condition)
    {
        fail(key, vector<string>{move(argument)}, location, condition);
    }

    void require_condition(bool condition, string_view expression, error_key_t key, string argument, const source_location &location)
    {
        if(!condition)
        {
            fail(key, move(argument), location, expression);
        }
    }

    void fail(error_key_t key, vector<string> argument_list, const source_location &location, string_view condition)
    {
        throw engine_error(key, move(argument_list), location, condition);
    }

    void require_condition(bool condition, string_view expression, error_key_t key, vector<string> argument_list, const source_location &location)
    {
        if(!condition)
        {
            fail(key, move(argument_list), location, expression);
        }
    }
}