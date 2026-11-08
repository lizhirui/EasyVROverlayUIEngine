#pragma once

#include "engine_interface_api.h"
#include <array>
#include <cstdint>
#include <vector>

enum class drawing_path_operation_t : uint8_t
{
    move = 0u,
    line = 1u,
    quadratic = 2u,
    cubic = 3u,
    arc = 4u,
    close = 5u
};

enum class drawing_fill_rule_t : uint8_t
{
    even_odd = 0u,
    non_zero = 1u
};

struct drawing_path_segment_t
{
    drawing_path_operation_t operation = drawing_path_operation_t::move;
    std::array<double, 6u> value_list{};
    bool clockwise = true;
    bool large_arc = false;
};

class drawing_path
{
    private:
        std::vector<drawing_path_segment_t> segment_list;
        drawing_fill_rule_t fill_rule = drawing_fill_rule_t::even_odd;

        drawing_path &append_segment(const drawing_path_segment_t &segment);

    public:
        ENGINE_INTERFACE_API drawing_path();
        ENGINE_INTERFACE_API const std::vector<drawing_path_segment_t> &get_segment_list() const;
        ENGINE_INTERFACE_API drawing_fill_rule_t get_fill_rule() const;
        ENGINE_INTERFACE_API void set_fill_rule(drawing_fill_rule_t value);
        ENGINE_INTERFACE_API void clear();
        ENGINE_INTERFACE_API drawing_path &move_to(double x, double y);
        ENGINE_INTERFACE_API drawing_path &line_to(double x, double y);
        ENGINE_INTERFACE_API drawing_path &quadratic_to(double control_x, double control_y, double end_x, double end_y);
        ENGINE_INTERFACE_API drawing_path &cubic_to(double control1_x, double control1_y, double control2_x, double control2_y, double end_x, double end_y);
        ENGINE_INTERFACE_API drawing_path &arc_to(double end_x, double end_y, double radius_x, double radius_y, double rotation_degree = 0.0, bool clockwise = true, bool large_arc = false);
        ENGINE_INTERFACE_API drawing_path &close();
};