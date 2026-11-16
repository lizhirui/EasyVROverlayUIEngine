#pragma once

#include "engine_interface_api.h"
#include <cstddef>
#include <cstdint>
#include <span>

namespace easyvrui
{
    ENGINE_INTERFACE_API void validate_drawing_coordinate_list(std::span<const double> value_list);
    ENGINE_INTERFACE_API void validate_drawing_radius_pair(double radius_x, double radius_y);
    ENGINE_INTERFACE_API void validate_drawing_thickness(double thickness);
    ENGINE_INTERFACE_API void validate_drawing_opacity(double opacity);
    ENGINE_INTERFACE_API void validate_drawing_rectangle(double left, double top, double width, double height);
    ENGINE_INTERFACE_API void validate_drawing_image(uint64_t width, uint64_t height, size_t pixel_byte_count);
}