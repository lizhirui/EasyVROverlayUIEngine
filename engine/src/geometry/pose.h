#pragma once

#include "quat.h"

struct pose_t
{
    vec3_t position;
    quat_t rotation;

    bool is_finite() const;
    pose_t operator*(const pose_t &b) const;
    pose_t get_inverse() const;
    vec3_t transform_point(vec3_t v) const;
};