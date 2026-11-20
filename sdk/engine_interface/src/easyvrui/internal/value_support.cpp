#include "value_support.h"
#include "easyvrui/serialization/wire_value.h"
#include "easyvrui/common/require.h"
#include "easyvrui/common/error.h"
#include "json_encode.h"
#include <cmath>
#include <string>

namespace easyvrui
{
    using namespace std;

    string encode_json(const json &value)
    {
        return wire::encode_json(value);
    }

    double read_number(const json &value, const string &field)
    {
        REQUIRE(value.is_number(), error_key_t::number_required, field);
        double result = value.get<double>();
        REQUIRE(isfinite(result), error_key_t::finite_number_required, field);
        return result;
    }
}