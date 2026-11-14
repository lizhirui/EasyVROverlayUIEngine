#include "value.h"
#include "text_encoding.h"
#include "json_encode.h"
#include <json.hpp>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace easyvr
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

    uint64_t convert_to_coordinate(double value)
    {
        REQUIRE(isfinite(value), error_key_t::finite_number_required, "coordinate");

        if(value <= 0.0)
        {
            return 0u;
        }

        if(value >= static_cast<double>(numeric_limits<uint64_t>::max()))
        {
            return numeric_limits<uint64_t>::max();
        }

        return static_cast<uint64_t>(value);
    }

    void validate_name(const u32string &name)
    {
        REQUIRE(!name.empty() && (name.find(U'\0') == u32string::npos), error_key_t::name_invalid);
    }
}