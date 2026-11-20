#include "meter_control.h"
#include "application_support.h"
#include <easyvrui.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

using namespace std;
using namespace easyvrui;

void meter_control::update_pointer_value(const control_input_event_args_t &event)
{
    double pointer_left = 0.0;

    if(event.has_position)
    {
        auto rectangle = get_absolute_rectangle();
        pointer_left = event.left - static_cast<double>(rectangle.left);
    }
    else
    {
        pointer_left = event.x;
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
    DEMO_REQUIRE(isfinite(new_value), error_key_t::finite_number_required, "value");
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
    auto text = U"Native custom control: " + demo_support::convert_str_to_u32str(to_string(percentage));
    context.draw_text(text + U"%", font, rectangle, TEXT_COLOR, true);
}

void meter_control::process_input(control_input_event_args_t &event)
{
    control::process_input(event);
    u32string pointer = event.hand;

    if(event.type == control_input_type_t::pointer_down)
    {
        active_pointer_set.insert(pointer);
        update_pointer_value(event);
        event.handled = true;
    }
    else if((event.type == control_input_type_t::pointer_move) && active_pointer_set.contains(pointer))
    {
        update_pointer_value(event);
        event.handled = true;
    }
    else if(event.type == control_input_type_t::pointer_up)
    {
        active_pointer_set.erase(pointer);
    }
    else if((event.type == control_input_type_t::key_down) && !event.key.empty())
    {
        auto key = parse_keyboard_key(event.key);

        if((key == keyboard_key_t::left) || (key == keyboard_key_t::right))
        {
            set_value(value + ((key == keyboard_key_t::left) ? -KEYBOARD_STEP : KEYBOARD_STEP));
            event.handled = true;
        }
    }
}