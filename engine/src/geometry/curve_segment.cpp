#include "curve_segment.h"
#include "common/error.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <limits>

using namespace std;

double get_effective_curvature(double width, double curvature)
{
    static constexpr double REVOLUTION = 2.0 * numbers::pi_v<double>;
    double angle = width * curvature;

    if(angle <= numeric_limits<double>::epsilon())
    {
        return 0.0;
    }

    if(angle >= REVOLUTION)
    {
        return (REVOLUTION * (1.0 - (2.0 * numeric_limits<double>::epsilon()))) / width;
    }

    return curvature;
}

size_t get_curve_segment_count(double width, double curvature, double maximum_sag_error, size_t maximum_segment_count, bool limit_to_budget)
{
    REQUIRE(((isfinite(width) && (width > 0.0)) && (isfinite(curvature) && (curvature > 0.0))) && ((isfinite(maximum_sag_error) && (maximum_sag_error > 0.0)) && (maximum_segment_count > 0u)), error_key_t::curvature_invalid);
    double total_angle = width * curvature;
    REQUIRE(isfinite(total_angle) && (total_angle < (2.0 * numbers::pi_v<double>)), error_key_t::curvature_invalid);
    double sag_fraction = (maximum_sag_error * curvature) * 0.5;
    double maximum_angle = min(numbers::pi_v<double> * 0.5, 4.0 * asin(sqrt(min(1.0, sag_fraction))));

    if(maximum_angle == 0.0)
    {
        return 1u;
    }

    double count = ceil(total_angle / maximum_angle);

    if(limit_to_budget && (count > static_cast<double>(maximum_segment_count)))
    {
        return maximum_segment_count;
    }

    REQUIRE(isfinite(count) && (count <= static_cast<double>(maximum_segment_count)), error_key_t::curvature_invalid);
    return max(size_t{1u}, static_cast<size_t>(count));
}

curve_segment_t get_curve_back_segment(double width, double curvature, size_t index, size_t count)
{
    REQUIRE(((isfinite(width) && (width > 0.0)) && (isfinite(curvature) && (curvature > 0.0))) && ((count > 0u) && (index < count)), error_key_t::curvature_invalid);
    double arc_width = width / static_cast<double>(count);
    double angle = curvature * (((static_cast<double>(index) + 0.5) * arc_width) - (width * 0.5));
    double half_angle = (curvature * arc_width) * 0.5;
    double chord_width = (2.0 * sin(half_angle)) / curvature;
    double half_sine = sin(half_angle * 0.5);
    double sag = ((2.0 * half_sine) * half_sine) / curvature;
    double center_half_sine = sin(angle * 0.5);
    vec3_t normal{-sin(angle), 0.0, cos(angle)};
    vec3_t center{sin(angle) / curvature, 0.0, ((2.0 * center_half_sine) * center_half_sine) / curvature};
    center = center + (normal * sag);
    vec3_t back_x{-cos(angle), 0.0, -sin(angle)};
    vec3_t back_y{0.0, 1.0, 0.0};
    vec3_t back_z = normal * -1.0;
    double u_min = static_cast<double>(index + size_t{1u}) / static_cast<double>(count);
    double u_max = static_cast<double>(index) / static_cast<double>(count);
    return curve_segment_t{center, back_x, back_y, back_z, chord_width, chord_width / arc_width, u_min, u_max};
}