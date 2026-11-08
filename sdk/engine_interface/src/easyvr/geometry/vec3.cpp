#include "vec3.h"
#include "common/error.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace easyvr
{
    using namespace std;

    bool vec3_t::is_equal(double left, double right)
    {
        if(!isfinite(left) || !isfinite(right))
        {
            return false;
        }

        double scale = max(1.0, max(fabs(left), fabs(right)));
        return fabs(left - right) <= (numeric_limits<double>::epsilon() * scale);
    }

    bool vec3_t::operator==(const vec3_t &other) const
    {
        return (is_equal(x, other.x) && is_equal(y, other.y)) && is_equal(z, other.z);
    }

    vec3_t vec3_t::operator+(vec3_t b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }

    vec3_t vec3_t::operator-(vec3_t b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }

    vec3_t vec3_t::operator*(double scalar) const
    {
        return {x * scalar, y * scalar, z * scalar};
    }

    double vec3_t::calculate_dot_product(vec3_t b) const
    {
        return ((x * b.x) + (y * b.y)) + (z * b.z);
    }

    vec3_t vec3_t::calculate_cross_product(vec3_t b) const
    {
        return {(y * b.z) - (z * b.y), (z * b.x) - (x * b.z), (x * b.y) - (y * b.x)};
    }

    double vec3_t::get_length() const
    {
        return hypot(x, y, z);
    }

    vec3_t vec3_t::get_normalized() const
    {
        REQUIRE((isfinite(x) && isfinite(y)) && isfinite(z), error_key_t::zero_direction);
        double scale = max({abs(x), abs(y), abs(z)});
        REQUIRE(scale > 0.0, error_key_t::zero_direction);
        vec3_t direction{x / scale, y / scale, z / scale};
        double size = direction.get_length();
        REQUIRE(scale > (numeric_limits<double>::epsilon() / size), error_key_t::zero_direction);
        return direction * (1.0 / size);
    }
}