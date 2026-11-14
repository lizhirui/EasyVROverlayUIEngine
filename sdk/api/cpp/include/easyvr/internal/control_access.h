#pragma once

#include "easyvr/control/container_control.h"
#include "easyvr/control/control.h"
#include "easyvr/control/control_base.h"
#include "easyvr/render/render_context.h"
#include <cstddef>
#include <optional>

namespace easyvr
{
    class numericupdown;
    class tabcontrol;
    class window;

    class control_access
    {
        public:
            ENGINE_INTERFACE_API static void get_property_container(const control_base &source, property_container &result);
            ENGINE_INTERFACE_API static void set_property_container(control_base &destination, const property_container &value, property_error_list_t *error_list = nullptr);
            ENGINE_INTERFACE_API static void render(const control &source, render_context &context);
            ENGINE_INTERFACE_API static void render_overlay(const control &source, render_context &context);
            ENGINE_INTERFACE_API static void process_input(control_base &destination, event_data_t &event);
            ENGINE_INTERFACE_API static text_editor *get_editor(control_base &source);
            ENGINE_INTERFACE_API static const text_editor *get_editor(const control_base &source);
            ENGINE_INTERFACE_API static rectangle_t get_input_rectangle(const control &source);
            ENGINE_INTERFACE_API static double get_content_top(const control &source);
            ENGINE_INTERFACE_API static std::optional<rectangle_t> get_managed_child_rectangle(const container_control &source, const control &child, const rectangle_t &rectangle);
            ENGINE_INTERFACE_API static render_rectangle_t get_menu_rectangle(const window &source);
            ENGINE_INTERFACE_API static size_t get_focus_target_count(const control &source);
            ENGINE_INTERFACE_API static size_t get_focus_target_index(const control &source);
            ENGINE_INTERFACE_API static void set_focus_target_index(control &destination, size_t value);
            ENGINE_INTERFACE_API static size_t get_focus_target_at(const tabcontrol &source, double left, double top);
            ENGINE_INTERFACE_API static size_t get_focus_target_at(const numericupdown &source, double left, double top);

            template <typename control_type>
            static decltype(auto) get_scroll_offset(const control_type &source)
            {
                return source.get_scroll_offset();
            }

            template <typename control_type>
            static decltype(auto) get_horizontal_scroll_offset(const control_type &source)
            {
                return source.get_horizontal_scroll_offset();
            }

            template <typename control_type>
            static decltype(auto) get_vertical_scroll_offset(const control_type &source)
            {
                return source.get_vertical_scroll_offset();
            }

            template <typename control_type>
            static decltype(auto) get_maximum_scroll_offset(const control_type &source)
            {
                return source.get_maximum_scroll_offset();
            }

            template <typename control_type>
            static decltype(auto) get_maximum_horizontal_scroll_offset(const control_type &source)
            {
                return source.get_maximum_horizontal_scroll_offset();
            }

            template <typename control_type>
            static decltype(auto) get_maximum_vertical_scroll_offset(const control_type &source)
            {
                return source.get_maximum_vertical_scroll_offset();
            }

            template <typename control_type>
            static decltype(auto) get_scroll_x(const control_type &source)
            {
                return source.get_scroll_x();
            }

            template <typename control_type>
            static decltype(auto) get_scroll_y(const control_type &source)
            {
                return source.get_scroll_y();
            }

            template <typename control_type>
            static decltype(auto) get_maximum_scroll_x(const control_type &source)
            {
                return source.get_maximum_scroll_x();
            }

            template <typename control_type>
            static decltype(auto) get_maximum_scroll_y(const control_type &source)
            {
                return source.get_maximum_scroll_y();
            }

            template <typename control_type>
            static decltype(auto) get_selection_anchor(const control_type &source)
            {
                return source.get_selection_anchor();
            }

            template <typename control_type>
            static decltype(auto) get_selection_active(const control_type &source)
            {
                return source.get_selection_active();
            }

            template <typename control_type, typename value_type>
            static void set_scroll_offset(control_type &destination, value_type value)
            {
                destination.set_scroll_offset(value);
            }

            template <typename control_type, typename value_type>
            static void set_horizontal_scroll_offset(control_type &destination, value_type value)
            {
                destination.set_horizontal_scroll_offset(value);
            }

            template <typename control_type, typename value_type>
            static void set_vertical_scroll_offset(control_type &destination, value_type value)
            {
                destination.set_vertical_scroll_offset(value);
            }

            template <typename control_type>
            static decltype(auto) get_selection_index_at(const control_type &source, double left, double top, const rectangle_t &rectangle)
            {
                return source.get_selection_index_at(left, top, rectangle);
            }
    };
}