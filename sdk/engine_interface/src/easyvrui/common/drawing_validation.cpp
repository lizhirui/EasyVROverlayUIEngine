#include "drawing_validation.h"
#include "error.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

using namespace std;

namespace easyvrui
{
    void validate_drawing_coordinate_list(span<const double> value_list)
    {
        for(double value : value_list)
        {
            REQUIRE(isfinite(value), error_key_t::invalid_drawing_coordinate);
        }
    }

    void validate_drawing_radius_pair(double radius_x, double radius_y)
    {
        REQUIRE((isfinite(radius_x) && isfinite(radius_y)) && ((radius_x >= 0.0) && (radius_y >= 0.0)), error_key_t::invalid_drawing_radius);
    }

    void validate_drawing_thickness(double thickness)
    {
        REQUIRE(isfinite(thickness) && (thickness > 0.0), error_key_t::invalid_drawing_thickness);
    }

    void validate_drawing_opacity(double opacity)
    {
        REQUIRE(isfinite(opacity) && ((opacity >= 0.0) && (opacity <= 1.0)), error_key_t::invalid_drawing_opacity);
    }

    void validate_drawing_rectangle(double left, double top, double width, double height)
    {
        validate_drawing_coordinate_list(array<double, 6u>{left, top, width, height, left + width, top + height});
        REQUIRE((width >= 0.0) && (height >= 0.0), error_key_t::invalid_drawing_rectangle);
    }

    void validate_drawing_image(uint64_t width, uint64_t height, size_t pixel_byte_count)
    {
        static constexpr uint64_t RGBA_BYTE_COUNT_PER_PIXEL = 4u;
        REQUIRE((width > 0u) && (height > 0u), error_key_t::invalid_drawing_image);
        REQUIRE(width <= (numeric_limits<uint64_t>::max() / height), error_key_t::drawing_image_size_overflow);
        uint64_t pixel_count = width * height;
        REQUIRE(pixel_count <= (numeric_limits<uint64_t>::max() / RGBA_BYTE_COUNT_PER_PIXEL), error_key_t::drawing_image_size_overflow);
        uint64_t expected_byte_count = pixel_count * RGBA_BYTE_COUNT_PER_PIXEL;
        REQUIRE(expected_byte_count <= static_cast<uint64_t>(numeric_limits<size_t>::max()), error_key_t::drawing_image_size_overflow);
        REQUIRE(static_cast<uint64_t>(pixel_byte_count) == expected_byte_count, error_key_t::invalid_drawing_image);
    }
}