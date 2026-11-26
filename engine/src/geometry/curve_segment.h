#pragma once

#include "geometry/vec3.h"
#include <cstddef>

using std::size_t;

struct curve_segment_t
{
    vec3_t position;
    vec3_t x_axis;
    vec3_t y_axis;
    vec3_t z_axis;
    double width = 0.0;
    double texel_aspect = 1.0;
    double u_min = 0.0;
    double u_max = 1.0;
};

double get_effective_curvature(double width, double curvature);
size_t get_curve_segment_count(double width, double curvature, double maximum_sag_error, size_t maximum_segment_count, bool limit_to_budget = false);
curve_segment_t get_curve_back_segment(double width, double curvature, size_t index, size_t count);