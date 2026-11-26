#pragma once

#include "engine_interface_api.h"
#include "control.h"
#include "event/event_container.h"
#include <cstdint>
#include <string>

namespace easyvrui
{
    class slider : public control
    {
        private:
            static constexpr double THUMB_RADIUS = 9.0;
            static constexpr double TRACK_THICKNESS = 4.0;
            static constexpr int64_t DEFAULT_MAXIMUM = 100;
            int64_t minimum = 0;
            int64_t maximum = DEFAULT_MAXIMUM;
            int64_t value = 0;
            orientation_t orientation = orientation_t::horizontal;
            bool dragging = false;
            std::u32string drag_hand;

            void update_from_pointer(control_input_event_args_t &event);

        protected:
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_minimum_changed;
            event_container<event_args_t> on_maximum_changed;
            event_container<event_args_t> on_value_changed;
            event_container<event_args_t> on_orientation_changed;
            event_container<event_args_t> on_drag_start;
            event_container<interaction_end_event_args_t> on_drag_end;

            ENGINE_INTERFACE_API explicit slider(const std::u32string &name);
            ENGINE_INTERFACE_API bool is_focusable() const override;
            ENGINE_INTERFACE_API virtual int64_t get_minimum() const;
            ENGINE_INTERFACE_API virtual void set_minimum(int64_t next);
            ENGINE_INTERFACE_API virtual int64_t get_maximum() const;
            ENGINE_INTERFACE_API virtual void set_maximum(int64_t next);
            ENGINE_INTERFACE_API virtual int64_t get_value() const;
            ENGINE_INTERFACE_API virtual void set_value(int64_t next);
            ENGINE_INTERFACE_API virtual orientation_t get_orientation() const;
            ENGINE_INTERFACE_API virtual void set_orientation(orientation_t next);
    };
}