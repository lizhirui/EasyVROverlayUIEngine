#include "screen.h"
#include "scrollpanel.h"
#include "render/render_context.h"
#include "core/ui_runtime.h"
#include "client/connection.h"
#include "window.h"
#include "serialization/protocol_key.h"
#include "common/text_encoding.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    using namespace std;

    screen::screen(const u32string &name) : control(name, U"screen")
    {
        set_background_color(0u);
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

        release_pointer();
        release_keyboard();
        auto previous = screen_id;
        screen_id = value;
        update_capture_state(false, 0u, 0u, 0.0, 0.0, false);
        notify_property_changed(U"screen_id", previous, screen_id, &on_screen_id_changed);
    }

    bool screen::get_screen_available() const
    {
        return screen_available;
    }

    double screen::get_capture_frame_rate() const
    {
        return capture_frame_rate;
    }

    double screen::get_render_frame_rate() const
    {
        return render_frame_rate;
    }

    void screen::set_visible(bool value)
    {
        if(!value)
        {
            release_pointer();
            release_keyboard();
        }

        control::set_visible(value);
    }

    void screen::set_enabled(bool value)
    {
        if(!value)
        {
            release_pointer();
            release_keyboard();
        }

        control::set_enabled(value);
    }

    bool screen::get_accept_pointer() const
    {
        return accept_pointer;
    }

    void screen::set_accept_pointer(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(accept_pointer == value)
        {
            return;
        }

        accept_pointer = value;

        if(!value)
        {
            release_pointer();
        }

        notify_property_changed(U"accept_pointer", true, &on_accept_pointer_changed);
    }

    bool screen::is_focusable() const
    {
        return accept_keyboard;
    }

    bool screen::get_accept_keyboard() const
    {
        return accept_keyboard;
    }

    void screen::set_accept_keyboard(bool value)
    {
        auto retained_owner = get_retained_owner();

        if(accept_keyboard == value)
        {
            return;
        }

        accept_keyboard = value;

        if(!value)
        {
            release_keyboard();

            if(get_focused())
            {
                get_runtime().set_focus(0u);
            }
        }

        notify_property_changed(U"accept_keyboard", true, &on_accept_keyboard_changed);
        get_runtime().sync_input_ui();
    }

    bool screen::get_enable_virtual_keyboard() const
    {
        return enable_virtual_keyboard;
    }

    void screen::set_enable_virtual_keyboard(bool value)
    {
        if(enable_virtual_keyboard == value)
        {
            return;
        }

        auto retained_owner = get_retained_owner();
        enable_virtual_keyboard = value;
        notify_property_changed(U"enable_virtual_keyboard", true, &on_enable_virtual_keyboard_changed);
        get_runtime().sync_input_ui(*this);
    }

    bool screen::get_enable_ime() const
    {
        return enable_ime;
    }

    void screen::set_enable_ime(bool value)
    {
        if(enable_ime == value)
        {
            return;
        }

        auto retained_owner = get_retained_owner();
        enable_ime = value;
        notify_property_changed(U"enable_ime", true, &on_enable_ime_changed);
        get_runtime().sync_input_ui(*this);
    }

    bool screen::forward_keyboard_input(string_view event_type, const u32string &value, bool shift, bool ctrl, bool alt, bool meta)
    {
        auto &runtime = get_runtime();
        auto owner = runtime.get_owning_window(*this);

        if(((!accept_keyboard || !runtime.is_interactable(*this)) || !owner) || owner->get_auxiliary())
        {
            return false;
        }

        if(!value.empty())
        {
            auto field = (event_type == "ime_submit") ? common_key_t::text : common_key_t::key;
            runtime.get_connection().send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::screen_keyboard_input)}, {get_common_key(common_key_t::window), owner->get_id()}, {get_common_key(common_key_t::screen_id), screen_id}, {get_common_key(common_key_t::event_type), event_type}, {get_common_key(field), convert_u32str_to_str(value)}, {get_common_key(common_key_t::shift), shift}, {get_common_key(common_key_t::ctrl), ctrl}, {get_common_key(common_key_t::alt), alt}, {get_common_key(common_key_t::meta), meta}});

            if(event_type == "key_down")
            {
                keyboard_window = owner->get_id();
            }
        }

        return true;
    }

    void screen::release_keyboard()
    {
        if(keyboard_window == 0u)
        {
            return;
        }

        uint64_t window_id = keyboard_window;
        keyboard_window = 0u;
        auto &runtime = get_runtime();

        if(runtime.get_connection().get_connected())
        {
            runtime.get_connection().send({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::screen_keyboard_input)}, {get_common_key(common_key_t::window), window_id}, {get_common_key(common_key_t::screen_id), screen_id}, {get_common_key(common_key_t::action), "release"}});
        }
    }

    render_rectangle_t screen::get_display_rectangle(const render_rectangle_t &rectangle) const
    {
        if((source_width == 0u) || (source_height == 0u))
        {
            return rectangle;
        }

        double horizontal_scale = rectangle.width / static_cast<double>(source_width);
        double vertical_scale = rectangle.height / static_cast<double>(source_height);
        double scale = min(horizontal_scale, vertical_scale);
        double width = static_cast<double>(source_width) * scale;
        double height = static_cast<double>(source_height) * scale;
        return {rectangle.left + ((rectangle.width - width) * 0.5), rectangle.top + ((rectangle.height - height) * 0.5), width, height};
    }

    bool screen::get_pointer_position(const control_input_event_args_t &event, double &horizontal, double &vertical, bool clamp_value) const
    {
        if(!event.has_local_position)
        {
            return false;
        }

        auto absolute = scrollpanel::get_unclipped_rectangle(*this);
        auto display = get_display_rectangle({0.0, 0.0, absolute.width, absolute.height});

        if((display.width <= 0.0) || (display.height <= 0.0))
        {
            return false;
        }

        horizontal = (event.x - display.left) / display.width;
        vertical = (event.y - display.top) / display.height;
        bool inside = ((horizontal >= 0.0) && (horizontal <= 1.0)) && ((vertical >= 0.0) && (vertical <= 1.0));

        if(clamp_value)
        {
            horizontal = clamp(horizontal, 0.0, 1.0);
            vertical = clamp(vertical, 0.0, 1.0);
        }

        return inside;
    }

    void screen::send_pointer_input(string_view action, double horizontal, double vertical, int64_t steps, bool horizontal_scroll, uint64_t window_id)
    {
        if(window_id == 0u)
        {
            auto owner = get_runtime().get_owning_window(*this);

            if(!owner)
            {
                return;
            }

            window_id = owner->get_id();
        }

        get_runtime().send_request({{get_request_key(request_key_t::op), get_operation_key(operation_key_t::screen_pointer_input)}, {get_common_key(common_key_t::window), window_id}, {get_common_key(common_key_t::screen_id), screen_id}, {get_common_key(common_key_t::x), horizontal}, {get_common_key(common_key_t::y), vertical}, {get_common_key(common_key_t::action), action}, {get_common_key(common_key_t::steps), steps}, {get_common_key(common_key_t::horizontal), horizontal_scroll}});
    }

    void screen::release_pointer(uint64_t window_id)
    {
        if(pointer_active)
        {
            pointer_active = false;
            send_pointer_input("up", pointer_horizontal, pointer_vertical, 0, false, window_id);
        }
    }

    void screen::update_capture_state(bool available, uint64_t width, uint64_t height, double capture_rate, double render_rate, bool from_engine)
    {
        auto retained_owner = get_retained_owner();
        bool size_changed = (source_width != (available ? width : 0u)) || (source_height != (available ? height : 0u));
        bool availability_changed = screen_available != available;
        bool first_report = from_engine && !capture_state_known;
        capture_state_known = from_engine;
        double previous_capture_rate = capture_frame_rate;
        double previous_render_rate = render_frame_rate;
        screen_available = available;
        source_width = available ? width : 0u;
        source_height = available ? height : 0u;
        const double NEXT_CAPTURE_RATE = available ? capture_rate : 0.0;
        const double NEXT_RENDER_RATE = available ? render_rate : 0.0;
        const uint64_t UPDATED_SCREEN_ID = screen_id;
        capture_frame_rate = NEXT_CAPTURE_RATE;
        render_frame_rate = NEXT_RENDER_RATE;

        if(!available)
        {
            release_pointer();
            release_keyboard();
        }

        if(availability_changed || size_changed)
        {
            invalidate();
        }

        if(availability_changed || first_report)
        {
            event_args_t event;
            auto &handler_list = available ? on_screen_restored : on_screen_unavailable;
            handler_list.call(*this, event);
        }

        if((!get_disposed() && (screen_id == UPDATED_SCREEN_ID)) && (capture_frame_rate == NEXT_CAPTURE_RATE))
        {
            notify_property_changed(U"capture_frame_rate", previous_capture_rate, NEXT_CAPTURE_RATE, &on_capture_frame_rate_changed, false);
        }

        if((!get_disposed() && (screen_id == UPDATED_SCREEN_ID)) && (render_frame_rate == NEXT_RENDER_RATE))
        {
            notify_property_changed(U"render_frame_rate", previous_render_rate, NEXT_RENDER_RATE, &on_render_frame_rate_changed, false);
        }
    }

    void screen::process_input(control_input_event_args_t &event)
    {
        control::process_input(event);

        if((!accept_pointer || !get_enabled()) || (!get_visible() || !screen_available))
        {
            release_pointer();
            return;
        }

        double horizontal = pointer_horizontal;
        double vertical = pointer_vertical;
        bool inside = get_pointer_position(event, horizontal, vertical, pointer_active);

        if(((event.type == control_input_type_t::pointer_down) && inside) && !pointer_active)
        {
            pointer_horizontal = horizontal;
            pointer_vertical = vertical;
            pointer_active = true;
            pointer_hand = event.hand;
            send_pointer_input("down", horizontal, vertical);
        }
        else if((event.type == control_input_type_t::pointer_move) && (pointer_active ? (event.hand == pointer_hand) : inside))
        {
            pointer_horizontal = horizontal;
            pointer_vertical = vertical;
            send_pointer_input("move", horizontal, vertical);
        }
        else if((event.type == control_input_type_t::pointer_up) && (pointer_active && (event.hand == pointer_hand)))
        {
            pointer_horizontal = horizontal;
            pointer_vertical = vertical;
            send_pointer_input("up", horizontal, vertical);
            pointer_active = false;
        }
        else if(((event.type == control_input_type_t::scroll) && inside) && (event.steps != 0))
        {
            pointer_horizontal = horizontal;
            pointer_vertical = vertical;
            int64_t native_step = event.horizontal ? event.steps : -static_cast<int64_t>(event.steps);
            send_pointer_input("scroll", horizontal, vertical, native_step, event.horizontal);
        }
    }

    void screen::render(render_context &context) const
    {
        auto rectangle = context.get_rectangle(*this);
        context.draw_control(*this, false);
        context.fill(rectangle, 0x000000ffu);
        context.draw_screen(screen_id, get_display_rectangle(rectangle), accept_pointer && get_enabled());
    }
}