#pragma once

#include "easyvrui/control/container_control.h"
#include "easyvrui/control/control.h"
#include "easyvrui/control/control_base.h"
#include "easyvrui/render/render_context.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace easyvrui
{
    class numericupdown;
    class tabcontrol;
    class window;

    class control_access
    {
        public:
            ENGINE_INTERFACE_API static std::shared_ptr<control_base> get_retained_owner(control_base &source);
            ENGINE_INTERFACE_API static std::weak_ptr<uint8_t> get_dispatch_token(const control_base &source);
            ENGINE_INTERFACE_API static void render(const control &source, render_context &context);
            ENGINE_INTERFACE_API static void render_overlay(const control &source, render_context &context);
            ENGINE_INTERFACE_API static void process_input(control_base &destination, control_input_event_args_t &event);
            ENGINE_INTERFACE_API static event_container<controller_event_args_t> &get_controller_input_event(control_base &source);
            ENGINE_INTERFACE_API static text_editor *get_editor(control_base &source);
            ENGINE_INTERFACE_API static const text_editor *get_editor(const control_base &source);
            ENGINE_INTERFACE_API static rectangle_t get_input_rectangle(const control &source);
            ENGINE_INTERFACE_API static double get_content_top(const control &source);
            ENGINE_INTERFACE_API static bool is_modal(const window &source);
            static int32_t visit_owned_control(const control_base &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context);
            static int32_t visit_owned_control(const control_collection &source, int32_t (*visit)(const std::shared_ptr<control> &, void *), void *context);
            ENGINE_INTERFACE_API static std::vector<control *> get_active_control_list(const container_control &source);
            ENGINE_INTERFACE_API static bool is_control_active(const container_control &source, const control &item);
            ENGINE_INTERFACE_API static std::optional<rectangle_t> get_managed_control_rectangle(const container_control &source, const control &item, const rectangle_t &rectangle);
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