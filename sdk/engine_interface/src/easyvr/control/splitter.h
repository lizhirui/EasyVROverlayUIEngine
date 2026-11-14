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

namespace easyvr
{
    struct render_rectangle_t;

    class splitter : public container_control
    {
        private:
            static constexpr std::u32string_view ORIENTATION_VERTICAL = U"vertical";
            static constexpr std::u32string_view ORIENTATION_HORIZONTAL = U"horizontal";
            static constexpr uint64_t DIVIDER_WIDTH = 8u;
            std::u32string orientation = std::u32string(ORIENTATION_VERTICAL);
            double split_position = 0.5;
            bool dragging = false;
            std::u32string active_hand;

            uint64_t get_first_extent(uint64_t total) const;
            render_rectangle_t get_divider_rectangle(const render_rectangle_t &rectangle) const;
            void update_split_from_pointer(double left, double top);
            void end_drag();

        protected:
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;

        public:
            event_container<event_data_t &> on_orientation_changed;
            event_container<event_data_t &> on_split_position_changed;
            event_container<event_data_t &> on_split_start;
            event_container<event_data_t &> on_split_end;

            ENGINE_INTERFACE_API explicit splitter(const std::u32string &name);
            ENGINE_INTERFACE_API virtual const std::u32string &get_orientation() const;
            ENGINE_INTERFACE_API virtual void set_orientation(const std::u32string &value);
            ENGINE_INTERFACE_API virtual double get_split_position() const;
            ENGINE_INTERFACE_API virtual void set_split_position(double value);
            ENGINE_INTERFACE_API void insert_child(size_t index, control &child, const std::u32string &text) override;
            ENGINE_INTERFACE_API void insert_child(size_t index, std::shared_ptr<control> child, const std::u32string &text) override;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"orientation", &splitter::get_orientation, &splitter::set_orientation);
                callback(U"split_position", &splitter::get_split_position, &splitter::set_split_position);
            }
    };
}