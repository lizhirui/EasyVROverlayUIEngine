#pragma once

#include "easyvrui/common/error.h"
#include "easyvrui/common/require.h"
#include <cmath>
#include <cstdint>

namespace easyvrui
{
    double get_range_fraction(double value, double minimum, double maximum);
    double get_range_value(double fraction, double minimum, double maximum);
    double get_stepped_range_value(double value, double step, double minimum, double maximum, bool increase);
    double get_snapped_range_value(double value, double minimum, double maximum, double step);
    double get_relative_coordinate(uint64_t value, uint64_t origin);

    template <typename control_type>
    void set_range_bound(control_type &item, double minimum, double maximum)
    {
        REQUIRE(std::isfinite(minimum) && std::isfinite(maximum), error_key_t::finite_number_required);
        REQUIRE(minimum < maximum, error_key_t::property_type_mismatch, "minimum/maximum");

        if(minimum >= item.get_maximum())
        {
            item.set_maximum(maximum);
            item.set_minimum(minimum);
        }
        else
        {
            item.set_minimum(minimum);
            item.set_maximum(maximum);
        }
    }
}