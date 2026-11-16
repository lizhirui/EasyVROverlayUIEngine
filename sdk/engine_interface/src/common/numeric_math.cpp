#include "numeric_math.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace easyvrui
{
    using namespace std;

    double get_range_fraction(double value, double minimum, double maximum)
    {
        if(value <= minimum)
        {
            return 0.0;
        }

        if(value >= maximum)
        {
            return 1.0;
        }

        double range = maximum - minimum;

        if(isfinite(range))
        {
            return clamp((value - minimum) / range, 0.0, 1.0);
        }

        return clamp(((value * 0.5) - (minimum * 0.5)) / ((maximum * 0.5) - (minimum * 0.5)), 0.0, 1.0);
    }

    double get_range_value(double fraction, double minimum, double maximum)
    {
        return lerp(minimum, maximum, fraction);
    }

    double get_stepped_range_value(double value, double step, double minimum, double maximum, bool increase)
    {
        if((increase && (value >= 0.0)) && (step >= (maximum - value)))
        {
            return maximum;
        }

        if((!increase && (value <= 0.0)) && (step >= (value - minimum)))
        {
            return minimum;
        }

        return clamp(value + (increase ? step : -step), minimum, maximum);
    }

    double get_snapped_range_value(double value, double minimum, double maximum, double step)
    {
        double snapped = minimum + (round((value - minimum) / step) * step);

        if(isfinite(snapped))
        {
            return clamp(snapped, minimum, maximum);
        }

        double residue = remainder(value, step) - remainder(minimum, step);
        double down = (residue >= 0.0) ? residue : (step + residue);
        double up = (residue >= 0.0) ? (step - residue) : -residue;
        bool increase = up <= down;
        return get_stepped_range_value(value, increase ? up : down, minimum, maximum, increase);
    }

    double get_relative_coordinate(uint64_t value, uint64_t origin)
    {
        return (value >= origin) ? static_cast<double>(value - origin) : -static_cast<double>(origin - value);
    }
}