#include "value.h"
#include "protocol_key.h"
#include <json.hpp>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

using namespace std;

controller_button_state_t get_controller_button_state(const json &value)
{
    auto joystick = value.value(get_common_key(common_key_t::joystick), json::object());
    return controller_button_state_t{value.value(get_common_key(common_key_t::trigger), false), value.value(get_common_key(common_key_t::grip), false), joystick.value(get_common_key(common_key_t::pressed), false), value.value(get_common_key(common_key_t::primary), false), value.value(get_common_key(common_key_t::secondary), false)};
}

double read_number(const json &value, string_view field)
{
    REQUIRE(value.is_number(), error_key_t::number_required, string(field));
    double result = value.get<double>();
    REQUIRE(isfinite(result), error_key_t::finite_number_required, string(field));
    return result;
}

uint64_t read_unsigned(const json &value, string_view field)
{
    REQUIRE(value.is_number_unsigned(), error_key_t::unsigned_integer_required, string(field));
    return value.get<uint64_t>();
}