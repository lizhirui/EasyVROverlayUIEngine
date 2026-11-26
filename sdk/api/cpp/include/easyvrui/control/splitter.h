#pragma once

#include "engine_interface_api.h"
#include "container_control.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace easyvrui
{
    struct render_rectangle_t;

    class splitter : public container_control
    {
        private:
            static constexpr uint64_t DIVIDER_WIDTH = 8u;
            static constexpr size_t PANE_COUNT = 2u;
            orientation_t orientation = orientation_t::vertical;
            double split_position = 0.5;
            bool dragging = false;
            std::u32string active_hand;

            uint64_t get_first_extent(uint64_t total) const;
            render_rectangle_t get_divider_rectangle(const render_rectangle_t &rectangle) const;
            void update_split_from_pointer(double left, double top);
            void end_drag(bool cancelled);

        protected:
            ENGINE_INTERFACE_API void validate_control(const control &child) const override;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_control_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_args_t> on_orientation_changed;
            event_container<event_args_t> on_split_position_changed;
            event_container<event_args_t> on_split_start;
            event_container<interaction_end_event_args_t> on_split_end;

            ENGINE_INTERFACE_API explicit splitter(const std::u32string &name);
            ENGINE_INTERFACE_API virtual orientation_t get_orientation() const;
            ENGINE_INTERFACE_API virtual void set_orientation(orientation_t value);
            ENGINE_INTERFACE_API virtual double get_split_position() const;
            ENGINE_INTERFACE_API virtual void set_split_position(double value);
    };
}