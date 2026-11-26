#include "pose.h"
#include "quat.h"
#include "vec3.h"

namespace easyvrui
{
    using namespace std;

    pose_t pose_t::operator*(const pose_t &b) const
    {
        auto orientation = rotation.get_normalized();
        return {position + orientation.rotate(b.position), (orientation * b.rotation.get_normalized()).get_normalized()};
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
}