#pragma once

#include "vec3.h"

struct quat_t
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 1.0;

    quat_t operator*(quat_t b) const;
    quat_t get_normalized() const;
    quat_t get_inverse() const;
    vec3_t rotate(vec3_t v) const;
    static quat_t get_axis(vec3_t v, double angle);
    static quat_t create_from_euler(vec3_t v);
    vec3_t get_euler_angle_vector() const;
    static quat_t create_from_axis_basis(vec3_t a, vec3_t b, vec3_t c);
    static quat_t blend(quat_t a, quat_t b, double t);
};