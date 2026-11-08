#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

class drawing_context;

struct drawing_rectangle_t
{
    double left = 0.0;
    double top = 0.0;
    double width = 0.0;
    double height = 0.0;
};

struct drawing_ellipse_t
{
    double center_x = 0.0;
    double center_y = 0.0;
    double radius_x = 0.0;
    double radius_y = 0.0;
};

struct drawing_path_t
{
    enum class operation_t : uint8_t
    {
        move = 0u,
        line = 1u,
        quadratic = 2u,
        cubic = 3u,
        arc = 4u,
        close = 5u
    };

    enum class fill_rule_t : uint8_t
    {
        even_odd = 0u,
        non_zero = 1u
    };

    struct segment_t
    {
        static constexpr size_t COORDINATE_CAPACITY = 6u;
        operation_t operation = operation_t::move;
        std::array<double, COORDINATE_CAPACITY> value_list{};
        bool clockwise = true;
        bool large_arc = false;
    };

    fill_rule_t fill_rule = fill_rule_t::even_odd;
    std::vector<segment_t> segment_list;
};

class drawing_command
{
    public:
        virtual ~drawing_command();
        virtual void execute(drawing_context &context) const = 0;
};

using drawing_command_list = std::vector<std::unique_ptr<const drawing_command>>;