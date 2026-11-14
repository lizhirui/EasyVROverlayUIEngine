#include "screen.h"
#include "render/render_context.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvr
{
    using namespace std;

    screen::screen(const u32string &name) : control(name, U"screen")
    {
    }

    uint64_t screen::get_screen_id() const
    {
        return screen_id;
    }

    void screen::set_screen_id(uint64_t value)
    {
        auto change = get_change_guard();

        if(screen_id == value)
        {
            return;
        }

        screen_id = value;
        update_capture_state(false);
    }

    bool screen::get_screen_available() const
    {
        return screen_available;
    }

    void screen::update_capture_state(bool available)
    {
        if(screen_available == available)
        {
            return;
        }

        screen_available = available;
        event_data_t event{*this, {}, available ? U"screen_restored" : U"screen_unavailable"};

        if(available)
        {
            on_screen_restored.call(*this, event);
        }
        else
        {
            on_screen_unavailable.call(*this, event);
        }

        invalidate();
    }

    void screen::render(render_context &context) const
    {
        context.draw_control(*this, false);
        context.draw_screen(screen_id, context.get_rectangle(*this));
    }

    void screen::get_property_container(property_container &result) const
    {
        visit_property_table([&](u32string_view property_name, auto getter, auto)
        {
            get_registered_property(*this, result, property_name, getter);
        });

        control::get_property_container(result);
    }

    void screen::set_property_container(const property_container &property_map, property_error_list_t *error_list)
    {
        auto change = get_change_guard();
        control::set_property_container(property_map, error_list);

        set_property_value(error_list, [&]()
        {
            visit_property_table([&](u32string_view property_name, auto getter, auto setter)
            {
                set_registered_property(*this, property_map, property_name, getter, setter);
            });
        });
    }

    void screen::process_property_change(event_data_t &event)
    {
        control::process_property_change(event);

        if(event.data.get_property<u32string>(U"property") == U"screen_id")
        {
            on_screen_id_changed.call(*this, event);
        }
    }
}