#include "pose.h"
#include "quat.h"
#include "vec3.h"
#include <cmath>

using namespace std;

bool pose_t::is_finite() const
{
    return ((isfinite(position.x) && isfinite(position.y)) && isfinite(position.z)) && ((isfinite(rotation.x) && isfinite(rotation.y)) && (isfinite(rotation.z) && isfinite(rotation.w)));
}

pose_t pose_t::operator*(const pose_t &b) const
{
    return {position + rotation.rotate(b.position), rotation * b.rotation};
}

pose_t pose_t::get_inverse() const
{
    auto q = rotation.get_inverse();
    return {q.rotate(position * -1.0), q};
}

vec3_t pose_t::transform_point(vec3_t v) const
{
    return position + rotation.rotate(v);
}