#include "progressbar.h"
#include "easyvrui/common/require.h"
#include "common/error.h"
#include "render/render_context.h"
#include "render/render_style.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    progressbar::progressbar(const u32string &name) : control(name, U"progressbar")
    {
        set_background_color(render_style::INPUT_BACKGROUND_COLOR);
    }

    int64_t progressbar::get_minimum() const
    {
        return minimum;
    }

    void progressbar::set_minimum(int64_t next)
    {
        REQUIRE(next < maximum, error_key_t::property_type_mismatch, "minimum");
        auto retained_owner = get_retained_owner();
        auto previous_bound = minimum;
        auto previous_value = value;
        minimum = next;
        value = clamp(value, minimum, maximum);
        auto committed_value = value;
        notify_property_changed(U"minimum", previous_bound, next, &on_minimum_changed);
        notify_property_changed(U"value", previous_value, committed_value, &on_value_changed);
    }

    int64_t progressbar::get_maximum() const
    {
        return maximum;
    }

    void progressbar::set_maximum(int64_t next)
    {
        REQUIRE(next > minimum, error_key_t::property_type_mismatch, "maximum");
        auto retained_owner = get_retained_owner();
        auto previous_bound = maximum;
        auto previous_value = value;
        maximum = next;
        value = clamp(value, minimum, maximum);
        auto committed_value = value;
        notify_property_changed(U"maximum", previous_bound, next, &on_maximum_changed);
        notify_property_changed(U"value", previous_value, committed_value, &on_value_changed);
    }

    int64_t progressbar::get_value() const
    {
        return value;
    }

    void progressbar::set_value(int64_t next)
    {
        auto retained_owner = get_retained_owner();
        auto previous = value;
        value = clamp(next, minimum, maximum);
        notify_property_changed(U"value", previous, value, &on_value_changed);
    }

    void progressbar::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.fill(rectangle, get_background_color());
        uint64_t span = static_cast<uint64_t>(maximum) - static_cast<uint64_t>(minimum);
        uint64_t offset = static_cast<uint64_t>(value) - static_cast<uint64_t>(minimum);
        double fraction = static_cast<double>(offset) / static_cast<double>(span);
        render_rectangle_t filled{rectangle.left, rectangle.top, rectangle.width * fraction, rectangle.height};
        context.fill(filled, get_enabled() ? render_style::FOCUSED_OUTLINE_COLOR : render_style::get_disabled_color(render_style::FOCUSED_OUTLINE_COLOR));
        context.outline(rectangle, render_style::NORMAL_OUTLINE_COLOR);
    }
}