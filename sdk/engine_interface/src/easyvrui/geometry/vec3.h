#pragma once

#include "engine_interface_api.h"

namespace easyvrui
{
    struct vec3_t
    {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;

        ENGINE_INTERFACE_API static bool is_equal(double left, double right);
        ENGINE_INTERFACE_API bool operator==(const vec3_t &other) const;
        ENGINE_INTERFACE_API vec3_t operator+(vec3_t b) const;
        ENGINE_INTERFACE_API vec3_t operator-(vec3_t b) const;
        ENGINE_INTERFACE_API vec3_t operator*(double scalar) const;
        ENGINE_INTERFACE_API double calculate_dot_product(vec3_t b) const;
        ENGINE_INTERFACE_API vec3_t calculate_cross_product(vec3_t b) const;
        ENGINE_INTERFACE_API double get_length() const;
        ENGINE_INTERFACE_API vec3_t get_normalized() const;
    };
}