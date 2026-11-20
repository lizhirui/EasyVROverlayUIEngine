#include "drawing_path.h"
#include "easyvrui/common/require.h"
#include "easyvrui/common/drawing_validation.h"
#include "easyvrui/common/error.h"
#include <cmath>
#include <vector>

using namespace std;

drawing_path &drawing_path::append_segment(const drawing_path_segment_t &segment)
{
    easyvrui::REQUIRE((segment.operation >= drawing_path_operation_t::move) && (segment.operation <= drawing_path_operation_t::close), easyvrui::error_key_t::invalid_drawing_path);

    if(segment.operation == drawing_path_operation_t::arc)
    {
        easyvrui::validate_drawing_radius_pair(segment.value_list[2u], segment.value_list[3u]);
    }

    for(double value : segment.value_list)
    {
        easyvrui::REQUIRE(isfinite(value), easyvrui::error_key_t::invalid_drawing_path);
    }

    easyvrui::REQUIRE((segment.operation == drawing_path_operation_t::move) || (!segment_list.empty() && (segment_list.back().operation != drawing_path_operation_t::close)), easyvrui::error_key_t::invalid_drawing_path);
    segment_list.push_back(segment);
    return *this;
}

drawing_path::drawing_path() = default;

const vector<drawing_path_segment_t> &drawing_path::get_segment_list() const
{
    return segment_list;
}

drawing_fill_rule_t drawing_path::get_fill_rule() const
{
    return fill_rule;
}

void drawing_path::set_fill_rule(drawing_fill_rule_t value)
{
    easyvrui::REQUIRE((value == drawing_fill_rule_t::even_odd) || (value == drawing_fill_rule_t::non_zero), easyvrui::error_key_t::invalid_drawing_path);
    fill_rule = value;
}

void drawing_path::clear()
{
    segment_list.clear();
}

drawing_path &drawing_path::move_to(double x, double y)
{
    return append_segment(drawing_path_segment_t{drawing_path_operation_t::move, {x, y}});
}

drawing_path &drawing_path::line_to(double x, double y)
{
    return append_segment(drawing_path_segment_t{drawing_path_operation_t::line, {x, y}});
}

drawing_path &drawing_path::quadratic_to(double control_x, double control_y, double end_x, double end_y)
{
    return append_segment(drawing_path_segment_t{drawing_path_operation_t::quadratic, {control_x, control_y, end_x, end_y}});
}

drawing_path &drawing_path::cubic_to(double control1_x, double control1_y, double control2_x, double control2_y, double end_x, double end_y)
{
    return append_segment(drawing_path_segment_t{drawing_path_operation_t::cubic, {control1_x, control1_y, control2_x, control2_y, end_x, end_y}});
}

drawing_path &drawing_path::arc_to(double end_x, double end_y, double radius_x, double radius_y, double rotation_degree, bool clockwise, bool large_arc)
{
    return append_segment(drawing_path_segment_t{drawing_path_operation_t::arc, {end_x, end_y, radius_x, radius_y, rotation_degree}, clockwise, large_arc});
}

drawing_path &drawing_path::close()
{
    return append_segment(drawing_path_segment_t{drawing_path_operation_t::close, {}});
}