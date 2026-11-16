#pragma once

#include "engine_interface_api.h"
#include "vec3.h"

namespace easyvrui
{
    struct quat_t
    {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        double w = 1.0;

        ENGINE_INTERFACE_API quat_t operator*(quat_t b) const;
        ENGINE_INTERFACE_API quat_t get_normalized() const;
        ENGINE_INTERFACE_API quat_t get_inverse() const;
        ENGINE_INTERFACE_API vec3_t rotate(vec3_t v) const;
        ENGINE_INTERFACE_API static quat_t get_axis(vec3_t v, double angle);
        ENGINE_INTERFACE_API static quat_t create_from_euler(vec3_t v);
        ENGINE_INTERFACE_API vec3_t get_euler_angle_vector() const;
        ENGINE_INTERFACE_API static quat_t create_from_axis_basis(vec3_t a, vec3_t b, vec3_t c);
        ENGINE_INTERFACE_API static quat_t blend(quat_t a, quat_t b, double t);
    };
}