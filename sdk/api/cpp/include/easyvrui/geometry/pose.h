#pragma once

#include "engine_interface_api.h"
#include "quat.h"

namespace easyvrui
{
    struct pose_t
    {
        vec3_t position;
        quat_t rotation;

        ENGINE_INTERFACE_API pose_t operator*(const pose_t &b) const;
        ENGINE_INTERFACE_API pose_t get_inverse() const;
        ENGINE_INTERFACE_API vec3_t transform_point(vec3_t v) const;
    };
}