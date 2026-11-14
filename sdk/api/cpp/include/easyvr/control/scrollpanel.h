#pragma once

#include "engine_interface_api.h"
#include "container_control.h"
#include "event/event_container.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace easyvr
{
    struct render_rectangle_t;

    class scrollpanel : public container_control
    {
        private:
            friend class ui_runtime;
            friend class control_access;
            static constexpr uint64_t SCROLL_STEP = 32u;
            struct geometry_t;

            enum class drag_axis_t
            {
                none,
                horizontal,
                vertical
            };

            bool horizontal_scrollbar_visible = true;
            bool vertical_scrollbar_visible = true;
            uint64_t horizontal_scroll_offset = 0u;
            uint64_t vertical_scroll_offset = 0u;
            drag_axis_t drag_axis = drag_axis_t::none;
            double drag_pointer_start = 0.0;
            uint64_t drag_offset_start = 0u;

            uint64_t get_content_extent(bool horizontal) const;
            uint64_t get_viewport_extent(bool horizontal) const;
            uint64_t get_maximum_offset(bool horizontal) const;
            void update_scroll_from_steps(int64_t steps);
            static geometry_t calculate_geometry(const control &item);
            render_rectangle_t get_scrollbar_track_rectangle(bool vertical, const render_rectangle_t &rectangle) const;
            render_rectangle_t get_scrollbar_thumb_rectangle(bool vertical, const render_rectangle_t &track) const;
            void update_scrollbar_drag(double coordinate);

        protected:
            ENGINE_INTERFACE_API virtual uint64_t get_horizontal_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_vertical_scroll_offset() const;
            ENGINE_INTERFACE_API virtual void set_vertical_scroll_offset(uint64_t value);
            ENGINE_INTERFACE_API virtual uint64_t get_maximum_vertical_scroll_offset() const;
            ENGINE_INTERFACE_API void get_property_container(property_container &result) const override;
            ENGINE_INTERFACE_API void set_property_container(const property_container &property_map, property_error_list_t *error_list = nullptr) override;
            ENGINE_INTERFACE_API void process_property_change(event_data_t &event) override;
            ENGINE_INTERFACE_API std::optional<rectangle_t> get_managed_child_rectangle(const control &child, const rectangle_t &rectangle) const override;
            ENGINE_INTERFACE_API void process_input(event_data_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            event_container<event_data_t &> on_horizontal_scrollbar_visible_changed;
            event_container<event_data_t &> on_vertical_scrollbar_visible_changed;
            event_container<event_data_t &> on_horizontal_scroll_offset_changed;
            event_container<event_data_t &> on_vertical_scroll_offset_changed;

            ENGINE_INTERFACE_API explicit scrollpanel(const std::u32string &name);
            ENGINE_INTERFACE_API virtual bool get_horizontal_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_horizontal_scrollbar_visible(bool value);
            ENGINE_INTERFACE_API virtual bool get_vertical_scrollbar_visible() const;
            ENGINE_INTERFACE_API virtual void set_vertical_scrollbar_visible(bool value);
            ENGINE_INTERFACE_API virtual render_rectangle_t get_viewport_rectangle(const render_rectangle_t &rectangle) const;
            ENGINE_INTERFACE_API static render_rectangle_t get_unclipped_rectangle(const control &item);
            ENGINE_INTERFACE_API static rectangle_t get_clipped_rectangle(const control &item);
            ENGINE_INTERFACE_API void insert_child(size_t index, control &child, const std::u32string &text) override;
            ENGINE_INTERFACE_API void insert_child(size_t index, std::shared_ptr<control> child, const std::u32string &text) override;
            ENGINE_INTERFACE_API std::shared_ptr<control> remove_child(control &child) override;
            ENGINE_INTERFACE_API void clear_child_list() override;

            template <typename callback_type>
            static constexpr void visit_property_table(callback_type &&callback)
            {
                callback(U"horizontal_scrollbar_visible", &scrollpanel::get_horizontal_scrollbar_visible, &scrollpanel::set_horizontal_scrollbar_visible);
                callback(U"vertical_scrollbar_visible", &scrollpanel::get_vertical_scrollbar_visible, &scrollpanel::set_vertical_scrollbar_visible);
                callback(U"horizontal_scroll_offset", &scrollpanel::get_horizontal_scroll_offset, &scrollpanel::set_horizontal_scroll_offset);
                callback(U"vertical_scroll_offset", &scrollpanel::get_vertical_scroll_offset, &scrollpanel::set_vertical_scroll_offset);
            }
    };
}