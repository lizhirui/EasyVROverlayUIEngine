#include "meter_control.h"
#include "easyvr/common/error.h"
#include "easyvr/common/keyboard_key.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/property.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/render/render_context.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

using namespace std;
using namespace easyvr;

void meter_control::update_pointer_value(const event_data_t &event)
{
    double pointer_left = 0.0;

    if(event.data.contains(U"left"))
    {
        auto rectangle = get_runtime().get_absolute_rect(*this);
        pointer_left = event.data.get_property<double>(U"left") - static_cast<double>(rectangle.left);
    }
    else
    {
        pointer_left = event.data.get_property<double>(U"x");
    }

    double width = max(1.0, static_cast<double>(get_rect().width) - (CONTENT_INSET * 2.0));
    set_value((pointer_left - CONTENT_INSET) / width);
}

meter_control::meter_control(const u32string &name) : control(name)
{
}

double meter_control::get_value() const
{
    return value;
}

void meter_control::set_value(double new_value)
{
    REQUIRE(isfinite(new_value), error_key_t::finite_number_required, "value");
    double normalized = clamp(new_value, 0.0, 1.0);

    if(normalized != value)
    {
        value = normalized;
        invalidate();
    }
}

bool meter_control::is_focusable() const
{
    return true;
}

void meter_control::render(render_context &context) const
{
    control::render(context);
    auto rectangle = context.get_rectangle(*this);
    double filled_width = max(0.0, rectangle.width - (CONTENT_INSET * 2.0)) * value;
    context.fill(render_rectangle_t{rectangle.left + CONTENT_INSET, rectangle.top + CONTENT_INSET, filled_width, max(0.0, rectangle.height - (CONTENT_INSET * 2.0))}, FILL_COLOR);
    auto percentage = static_cast<uint64_t>(nearbyint(value * PERCENTAGE_SCALE));
    auto text = U"Native custom control: " + convert_str_to_u32str(to_string(percentage));
    context.draw_text(text + U"%", font, rectangle, TEXT_COLOR, true);
}

void meter_control::process_input(event_data_t &event)
{
    control::process_input(event);
    u32string pointer = event.data.contains(U"pointer") ? event.data.get_property<u32string>(U"pointer") : u32string{};

    if(event.name == U"pointer_down")
    {
        active_pointer_set.insert(pointer);
        update_pointer_value(event);
        event.data.remove(U"handled");
        event.data.insert(U"handled", true);
    }
    else if((event.name == U"pointer_move") && active_pointer_set.contains(pointer))
    {
        update_pointer_value(event);
        event.data.remove(U"handled");
        event.data.insert(U"handled", true);
    }
    else if(event.name == U"pointer_up")
    {
        active_pointer_set.erase(pointer);
    }
    else if((event.name == U"key_down") && event.data.contains(U"key"))
    {
        auto key = parse_keyboard_key(event.data.get_property<u32string>(U"key"));

        if((key == keyboard_key_t::left) || (key == keyboard_key_t::right))
        {
            set_value(value + ((key == keyboard_key_t::left) ? -KEYBOARD_STEP : KEYBOARD_STEP));
            event.data.remove(U"handled");
            event.data.insert(U"handled", true);
        }
    }
}