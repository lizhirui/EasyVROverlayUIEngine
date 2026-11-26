#include "quat.h"
#include "easyvrui/common/require.h"
#include "vec3.h"
#include "common/error.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace easyvrui
{
    using namespace std;

    quat_t quat_t::operator*(quat_t b) const
    {
        return {(((w * b.x) + (x * b.w)) + (y * b.z)) - (z * b.y), (((w * b.y) - (x * b.z)) + (y * b.w)) + (z * b.x), (((w * b.z) + (x * b.y)) - (y * b.x)) + (z * b.w), (((w * b.w) - (x * b.x)) - (y * b.y)) - (z * b.z)};
    }

    quat_t quat_t::get_normalized() const
    {
        REQUIRE((isfinite(x) && isfinite(y)) && (isfinite(z) && isfinite(w)), error_key_t::invalid_rotation);
        double scale = max({abs(x), abs(y), abs(z), abs(w)});
        REQUIRE(scale > 0.0, error_key_t::invalid_rotation);
        quat_t rotation{x / scale, y / scale, z / scale, w / scale};
        double size = sqrt((((rotation.x * rotation.x) + (rotation.y * rotation.y)) + (rotation.z * rotation.z)) + (rotation.w * rotation.w));
        return {rotation.x / size, rotation.y / size, rotation.z / size, rotation.w / size};
    }

    quat_t quat_t::get_inverse() const
    {
        auto q = get_normalized();
        return {-q.x, -q.y, -q.z, q.w};
    }

    vec3_t quat_t::rotate(vec3_t v) const
    {
        auto q = get_normalized();
        double maximum = max({abs(v.x), abs(v.y), abs(v.z)});
        // Each Hamilton product component can sum four terms.
        constexpr double SAFE_COMPONENT_LIMIT = numeric_limits<double>::max() / 4.0;
        double scale = (isfinite(maximum) && (maximum > SAFE_COMPONENT_LIMIT)) ? maximum : 1.0;

        if(scale != 1.0)
        {
            v = {v.x / scale, v.y / scale, v.z / scale};
        }

        auto result = (q * quat_t{v.x, v.y, v.z, 0.0}) * q.get_inverse();
        return {result.x * scale, result.y * scale, result.z * scale};
    }

    quat_t quat_t::get_axis(vec3_t v, double angle)
    {
        static constexpr double QUATERNION_PERIOD_DEGREES = 720.0;
        REQUIRE(isfinite(angle), error_key_t::invalid_rotation);
        auto axis = v.get_normalized();
        double a = remainder(angle, QUATERNION_PERIOD_DEGREES) * (numbers::pi / 360.0);
        return {axis.x * sin(a), axis.y * sin(a), axis.z * sin(a), cos(a)};
    }

    quat_t quat_t::create_from_euler(vec3_t v)
    {
        return ((get_axis({0.0, 0.0, 1.0}, v.z) * get_axis({0.0, 1.0, 0.0}, v.y)) * get_axis({1.0, 0.0, 0.0}, v.x)).get_normalized();
    }

    vec3_t quat_t::get_euler_angle_vector() const
    {
        auto q = get_normalized();
        double difference = hypot(q.w + q.y, q.x - q.z);
        double sum = hypot(q.w - q.y, q.x + q.z);
        double first = atan2(q.x - q.z, q.w + q.y);
        double second = atan2(q.x + q.z, q.w - q.y);

        if(difference <= numeric_limits<double>::epsilon())
        {
            first = second;
        }
        else if(sum <= numeric_limits<double>::epsilon())
        {
            second = first;
        }

        double rx = remainder(first + second, numbers::pi * 2.0);
        double ry = (2.0 * atan2(difference, sum)) - (numbers::pi * 0.5);
        double rz = remainder(second - first, numbers::pi * 2.0);
        return {rx * (180.0 / numbers::pi), ry * (180.0 / numbers::pi), rz * (180.0 / numbers::pi)};
    }

    quat_t quat_t::create_from_axis_basis(vec3_t a, vec3_t b, vec3_t c)
    {
        double trace = (a.x + b.y) + c.z;
        quat_t result;

        if(trace > 0.0)
        {
            double s = sqrt(trace + 1.0) * 2.0;
            result = {(b.z - c.y) / s, (c.x - a.z) / s, (a.y - b.x) / s, s / 4.0};
        }
        else if((a.x > b.y) && (a.x > c.z))
        {
            double s = sqrt(((1.0 + a.x) - b.y) - c.z) * 2.0;
            result = {s / 4.0, (b.x + a.y) / s, (c.x + a.z) / s, (b.z - c.y) / s};
        }
        else if(b.y > c.z)
        {
            double s = sqrt(((1.0 + b.y) - a.x) - c.z) * 2.0;
            result = {(b.x + a.y) / s, s / 4.0, (c.y + b.z) / s, (c.x - a.z) / s};
        }
        else
        {
            double s = sqrt(((1.0 + c.z) - a.x) - b.y) * 2.0;
            result = {(c.x + a.z) / s, (c.y + b.z) / s, s / 4.0, (a.y - b.x) / s};
        }

        return result.get_normalized();
    }

    quat_t quat_t::blend(quat_t a, quat_t b, double t)
    {
        a = a.get_normalized();
        b = b.get_normalized();

        if(((((a.x * b.x) + (a.y * b.y)) + (a.z * b.z)) + (a.w * b.w)) < 0.0)
        {
            b = {-b.x, -b.y, -b.z, -b.w};
        }

        return quat_t{a.x + ((b.x - a.x) * t), a.y + ((b.y - a.y) * t), a.z + ((b.z - a.z) * t), a.w + ((b.w - a.w) * t)}.get_normalized();
    }
}