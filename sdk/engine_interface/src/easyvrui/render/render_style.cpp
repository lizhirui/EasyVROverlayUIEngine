#include "render_style.h"
#include <cstdint>

namespace easyvrui
{
    using namespace std;

    uint32_t render_style::get_disabled_color(uint32_t color)
    {
        return (color & COLOR_RGB_MASK) | ((color & COLOR_ALPHA_MASK) / DISABLED_ALPHA_DIVISOR);
    }
}