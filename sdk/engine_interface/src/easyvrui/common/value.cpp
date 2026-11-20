#include "value.h"
#include "easyvrui/common/require.h"
#include "value_validation.h"
#include "error.h"
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace easyvrui
{
    using namespace std;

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