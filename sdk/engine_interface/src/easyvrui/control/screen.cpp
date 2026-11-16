#include "screen.h"
#include "render/render_context.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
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
        auto retained_owner = get_retained_owner();

        if(screen_id == value)
        {
            return;
        }

        property_value previous = screen_id;
        screen_id = value;
        update_capture_state(false);
        notify_property_changed(U"screen_id", previous, screen_id, &on_screen_id_changed);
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
}