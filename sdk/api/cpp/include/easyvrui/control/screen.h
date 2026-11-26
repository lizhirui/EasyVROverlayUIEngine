#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "common/value.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>
#include <string_view>

namespace easyvrui
{
    struct render_rectangle_t;

    class screen : public control
    {
        private:
            friend class ui_runtime;
            uint64_t screen_id = 0u;
            uint64_t source_width = 0u;
            uint64_t source_height = 0u;
            uint64_t keyboard_window = 0u;
            double pointer_horizontal = 0.0;
            double pointer_vertical = 0.0;
            double capture_frame_rate = 0.0;
            double render_frame_rate = 0.0;
            bool accept_pointer = false;
            bool accept_keyboard = false;
            bool enable_virtual_keyboard = true;
            bool enable_ime = false;
            bool screen_available = false;
            bool capture_state_known = false;
            bool pointer_active = false;
            std::u32string pointer_hand;

            render_rectangle_t get_display_rectangle(const render_rectangle_t &rectangle) const;
            bool get_pointer_position(const control_input_event_args_t &event, double &horizontal, double &vertical, bool clamp_value) const;
            void send_pointer_input(std::string_view action, double horizontal, double vertical, int64_t steps = 0, bool horizontal_scroll = false, uint64_t window_id = 0u);
            void release_pointer(uint64_t window_id = 0u);
            bool forward_keyboard_input(std::string_view event_type, const std::u32string &value, bool shift = false, bool ctrl = false, bool alt = false, bool meta = false);
            void release_keyboard();
            void update_capture_state(bool available, uint64_t width, uint64_t height, double capture_rate, double render_rate, bool from_engine = true);

        protected:
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_screen_id_changed;
            event_container<event_args_t> on_accept_pointer_changed;
            event_container<event_args_t> on_accept_keyboard_changed;
            event_container<event_args_t> on_enable_virtual_keyboard_changed;
            event_container<event_args_t> on_enable_ime_changed;
            event_container<event_args_t> on_screen_unavailable;
            event_container<event_args_t> on_screen_restored;
            event_container<event_args_t> on_capture_frame_rate_changed;
            event_container<event_args_t> on_render_frame_rate_changed;

            ENGINE_INTERFACE_API explicit screen(const std::u32string &name);
            ENGINE_INTERFACE_API virtual uint64_t get_screen_id() const;
            ENGINE_INTERFACE_API virtual void set_screen_id(uint64_t value);
            ENGINE_INTERFACE_API void set_visible(bool value) override;
            ENGINE_INTERFACE_API void set_enabled(bool value) override;
            ENGINE_INTERFACE_API virtual bool get_screen_available() const;
            ENGINE_INTERFACE_API virtual double get_capture_frame_rate() const;
            ENGINE_INTERFACE_API virtual double get_render_frame_rate() const;
            ENGINE_INTERFACE_API virtual bool get_accept_pointer() const;
            ENGINE_INTERFACE_API virtual void set_accept_pointer(bool value);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual bool get_accept_keyboard() const;
            ENGINE_INTERFACE_API virtual void set_accept_keyboard(bool value);
            ENGINE_INTERFACE_API virtual bool get_enable_virtual_keyboard() const;
            ENGINE_INTERFACE_API virtual void set_enable_virtual_keyboard(bool value);
            ENGINE_INTERFACE_API virtual bool get_enable_ime() const;
            ENGINE_INTERFACE_API virtual void set_enable_ime(bool value);
    };
}