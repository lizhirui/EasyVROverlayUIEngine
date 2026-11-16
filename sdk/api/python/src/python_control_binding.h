#pragma once

#include "python_control_hook.h"
#include "python_protected_access.h"
#include "python_override_support.h"
#include "python_event_binding.h"
#include "python_property_binding.h"
#include "python_rect.h"
#include "python_render_context.h"
#include "easyvrui/common/color.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/common/value.h"
#include "easyvrui/control/control.h"
#include "easyvrui/control/grid.h"
#include "easyvrui/control/control_base.h"
#include "_internal/binding_support.h"
#include "easyvrui/control/property.h"
#include "easyvrui/control/reference_object.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/window.h"
#include <Python.h>
#include <pybind11/functional.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>

class python_control_binding : private python_override_support
{
    private:
        template <typename native_type>
        static decltype(auto) get_hook(native_type &self)
        {
            using hook_type = std::conditional_t<std::is_const_v<native_type>, const python_control_hook, python_control_hook>;
            auto *hook = dynamic_cast<hook_type *>(&self);
            easyvrui::REQUIRE(hook != nullptr, easyvrui::error_key_t::operation_failed, "Python control hook is unavailable");
            return *hook;
        }

        template <typename value_type>
        static value_type get_value(pybind11::handle value, [[maybe_unused]] std::string_view property_name)
        {
            if constexpr(std::is_same_v<value_type, bool>)
            {
                easyvrui::REQUIRE(pybind11::isinstance<pybind11::bool_>(value), easyvrui::error_key_t::property_type_mismatch);
            }
            else if constexpr(std::is_integral_v<value_type> && !std::is_same_v<value_type, uint32_t>)
            {
                easyvrui::REQUIRE(pybind11::isinstance<pybind11::int_>(value) && !pybind11::isinstance<pybind11::bool_>(value), easyvrui::error_key_t::property_type_mismatch);
            }
            else if constexpr(std::is_floating_point_v<value_type>)
            {
                easyvrui::REQUIRE((pybind11::isinstance<pybind11::float_>(value) || pybind11::isinstance<pybind11::int_>(value)) && !pybind11::isinstance<pybind11::bool_>(value), easyvrui::error_key_t::property_type_mismatch);
            }

            if constexpr(std::is_same_v<value_type, easyvrui::rectangle_t>)
            {
                return value.cast<python_rect>().get_value();
            }
            else if constexpr(std::is_same_v<value_type, easyvrui::reference_object_t>)
            {
                return python_property_binding::get_reference(value);
            }
            else if constexpr(std::is_same_v<value_type, std::set<easyvrui::reference_object_type_t>>)
            {
                easyvrui::REQUIRE(pybind11::isinstance<pybind11::set>(value) || (PyFrozenSet_Check(value.ptr()) != 0), easyvrui::error_key_t::property_type_mismatch);
                std::set<easyvrui::reference_object_type_t> result;

                for(auto item : pybind11::reinterpret_borrow<pybind11::iterable>(value))
                {
                    result.insert(python_property_binding::get_reference(item).type);
                }

                return result;
            }
            else if constexpr(std::is_same_v<value_type, uint32_t>)
            {
                if(pybind11::isinstance<easyvrui::color_t>(value))
                {
                    easyvrui::REQUIRE(property_name.ends_with("color"), easyvrui::error_key_t::property_type_mismatch);
                    return value.cast<easyvrui::color_t>().value;
                }

                easyvrui::REQUIRE(pybind11::isinstance<pybind11::int_>(value) && !pybind11::isinstance<pybind11::bool_>(value), easyvrui::error_key_t::property_type_mismatch);
                return value.cast<uint32_t>();
            }
            else if constexpr(std::is_same_v<value_type, easyvrui::grid_selection_mode_t>)
            {
                if(pybind11::isinstance<pybind11::str>(value))
                {
                    auto mode = value.cast<std::u32string>();
                    easyvrui::REQUIRE((mode == U"cell") || (mode == U"row"), easyvrui::error_key_t::property_type_mismatch);
                    return (mode == U"cell") ? easyvrui::grid_selection_mode_t::cell : easyvrui::grid_selection_mode_t::row;
                }

                easyvrui::REQUIRE(pybind11::isinstance<easyvrui::grid_selection_mode_t>(value), easyvrui::error_key_t::property_type_mismatch);
                return value.cast<easyvrui::grid_selection_mode_t>();
            }
            else if constexpr(std::is_same_v<value_type, easyvrui::startup_position_t>)
            {
                return python_property_binding::get_startup_position(value);
            }
            else if constexpr(std::is_same_v<value_type, easyvrui::tab_position_t>)
            {
                return python_property_binding::get_tab_position(value);
            }
            else
            {
                return value.cast<value_type>();
            }
        }

        template <typename value_type>
        using base_argument_type = std::conditional_t<std::is_same_v<std::remove_cvref_t<value_type>, easyvrui::render_context>, python_render_context &, std::conditional_t<std::is_same_v<std::remove_cvref_t<value_type>, easyvrui::rectangle_t>, python_rect, value_type>>;

        template <typename target_type, typename value_type>
        static decltype(auto) get_base_argument(value_type &&value, const easyvrui::control &owner)
        {
            if constexpr(std::is_same_v<std::remove_cvref_t<target_type>, easyvrui::render_context>)
            {
                return value.get_native_context(owner);
            }
            else if constexpr(std::is_same_v<std::remove_cvref_t<target_type>, easyvrui::rectangle_t>)
            {
                return value.get_value();
            }
            else
            {
                return std::forward<value_type>(value);
            }
        }

        template <typename value_type>
        static pybind11::object get_base_result(value_type &&value, const easyvrui::control &owner)
        {
            using type = std::remove_cvref_t<value_type>;

            if constexpr(std::is_same_v<type, easyvrui::rectangle_t>)
            {
                return pybind11::cast(python_rect(value));
            }
            else if constexpr(std::is_same_v<type, std::optional<easyvrui::rectangle_t>>)
            {
                return value ? pybind11::cast(python_rect(*value)) : pybind11::none();
            }
            else
            {
                return pybind11::cast(std::forward<value_type>(value), pybind11::return_value_policy::reference_internal, pybind11::cast(&owner, pybind11::return_value_policy::reference));
            }
        }

        template <typename native_type, typename alias_type, typename result_type, typename method_type, typename... argument_type_list>
        static pybind11::object invoke_base_method(native_type &self, const char *name, method_type method, base_argument_type<argument_type_list>... argument_list)
        {
            python_protected_access::require_access(pybind11::cast(&self, pybind11::return_value_policy::reference), name);
            auto *alias = dynamic_cast<alias_type *>(&self);
            easyvrui::REQUIRE(alias != nullptr, easyvrui::error_key_t::operation_failed);

            if constexpr(std::is_void_v<result_type>)
            {
                std::invoke(method, *alias, get_base_argument<argument_type_list>(argument_list, self)...);
                return pybind11::none();
            }
            else
            {
                decltype(auto) value = std::invoke(method, *alias, get_base_argument<argument_type_list>(argument_list, self)...);
                return get_base_result(std::forward<decltype(value)>(value), self);
            }
        }

    public:
        template <typename native_type, typename alias_type, typename class_type>
        static void bind_control_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_text_control_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_selection_control_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_item_control_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "get_vertical_scrollbar_visible", &alias_type::call_base_get_vertical_scrollbar_visible);
            bind_base_method<native_type, alias_type>(type, "begin_scrollbar_drag", &alias_type::call_base_begin_scrollbar_drag, pybind11::arg("left"), pybind11::arg("top"));
            bind_base_method<native_type, alias_type>(type, "update_scrollbar_drag", &alias_type::call_base_update_scrollbar_drag, pybind11::arg("left"), pybind11::arg("top"));
            bind_base_method<native_type, alias_type>(type, "end_scrollbar_drag", &alias_type::call_base_end_scrollbar_drag);
            bind_base_method<native_type, alias_type>(type, "refresh_item_list", &alias_type::call_base_refresh_item_list);
            bind_base_method<native_type, alias_type>(type, "notify_selection_changed", &alias_type::call_base_notify_selection_changed, pybind11::arg("previous_index"), pybind11::arg("previous_item"), pybind11::arg("next_index"), pybind11::arg("next_item"));
            bind_base_method<native_type, alias_type>(type, "notify_item_list_changed", &alias_type::call_base_notify_item_list_changed, pybind11::arg("previous"), pybind11::arg("previous_index"), pybind11::arg("previous_item"), pybind11::arg("previous_scroll"));
            bind_base_method<native_type, alias_type>(type, "get_scroll_offset", &alias_type::call_base_get_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "set_scroll_offset", &alias_type::call_base_set_scroll_offset, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "get_maximum_scroll_offset", &alias_type::call_base_get_maximum_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "handle_item_list_changed", &alias_type::call_base_handle_item_list_changed, pybind11::arg("previous"));
            bind_base_method<native_type, alias_type>(type, "render_item_list", &alias_type::call_base_render_item_list, pybind11::arg("context"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_container_control_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("item"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_panel_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("item"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_tabpage_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("item"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_label_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_button_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_textbox_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "get_selection_anchor", &alias_type::call_base_get_selection_anchor);
            bind_base_method<native_type, alias_type>(type, "get_selection_active", &alias_type::call_base_get_selection_active);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_combobox_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "get_vertical_scrollbar_visible", &alias_type::call_base_get_vertical_scrollbar_visible);
            bind_base_method<native_type, alias_type>(type, "begin_scrollbar_drag", &alias_type::call_base_begin_scrollbar_drag, pybind11::arg("left"), pybind11::arg("top"));
            bind_base_method<native_type, alias_type>(type, "update_scrollbar_drag", &alias_type::call_base_update_scrollbar_drag, pybind11::arg("left"), pybind11::arg("top"));
            bind_base_method<native_type, alias_type>(type, "end_scrollbar_drag", &alias_type::call_base_end_scrollbar_drag);
            bind_base_method<native_type, alias_type>(type, "refresh_item_list", &alias_type::call_base_refresh_item_list);
            bind_base_method<native_type, alias_type>(type, "notify_selection_changed", &alias_type::call_base_notify_selection_changed, pybind11::arg("previous_index"), pybind11::arg("previous_item"), pybind11::arg("next_index"), pybind11::arg("next_item"));
            bind_base_method<native_type, alias_type>(type, "notify_item_list_changed", &alias_type::call_base_notify_item_list_changed, pybind11::arg("previous"), pybind11::arg("previous_index"), pybind11::arg("previous_item"), pybind11::arg("previous_scroll"));
            bind_base_method<native_type, alias_type>(type, "get_scroll_offset", &alias_type::call_base_get_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "set_scroll_offset", &alias_type::call_base_set_scroll_offset, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "get_maximum_scroll_offset", &alias_type::call_base_get_maximum_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "handle_item_list_changed", &alias_type::call_base_handle_item_list_changed, pybind11::arg("previous"));
            bind_base_method<native_type, alias_type>(type, "render_item_list", &alias_type::call_base_render_item_list, pybind11::arg("context"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_listbox_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "refresh_item_list", &alias_type::call_base_refresh_item_list);
            bind_base_method<native_type, alias_type>(type, "notify_selection_changed", &alias_type::call_base_notify_selection_changed, pybind11::arg("previous_index"), pybind11::arg("previous_item"), pybind11::arg("next_index"), pybind11::arg("next_item"));
            bind_base_method<native_type, alias_type>(type, "notify_item_list_changed", &alias_type::call_base_notify_item_list_changed, pybind11::arg("previous"), pybind11::arg("previous_index"), pybind11::arg("previous_item"), pybind11::arg("previous_scroll"));
            bind_base_method<native_type, alias_type>(type, "get_scroll_offset", &alias_type::call_base_get_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "set_scroll_offset", &alias_type::call_base_set_scroll_offset, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "get_maximum_scroll_offset", &alias_type::call_base_get_maximum_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "handle_item_list_changed", &alias_type::call_base_handle_item_list_changed, pybind11::arg("previous"));
            bind_base_method<native_type, alias_type>(type, "render_item_list", &alias_type::call_base_render_item_list, pybind11::arg("context"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_tabcontrol_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("item"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "notify_selected_index", &alias_type::call_base_notify_selected_index, pybind11::arg("previous"));
            bind_base_method<native_type, alias_type>(type, "get_focus_target_at", &alias_type::call_base_get_focus_target_at, pybind11::arg("left"), pybind11::arg("top"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_window_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("item"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_menu_rectangle", &alias_type::call_base_get_menu_rectangle);
            bind_base_method<native_type, alias_type>(type, "render_window_frame", &alias_type::call_base_render_window_frame, pybind11::arg("context"), pybind11::arg("spatial_handle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_checkbox_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_radiobutton_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_numericupdown_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_at", &alias_type::call_base_get_focus_target_at, pybind11::arg("left"), pybind11::arg("top"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_slider_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_progressbar_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_scrollpanel_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("child"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_horizontal_scroll_offset", &alias_type::call_base_get_horizontal_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "set_horizontal_scroll_offset", &alias_type::call_base_set_horizontal_scroll_offset, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "get_vertical_scroll_offset", &alias_type::call_base_get_vertical_scroll_offset);
            bind_base_method<native_type, alias_type>(type, "set_vertical_scroll_offset", &alias_type::call_base_set_vertical_scroll_offset, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "get_maximum_vertical_scroll_offset", &alias_type::call_base_get_maximum_vertical_scroll_offset);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_image_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_splitter_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("child"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("child"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_screen_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_menu_container_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("child"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("child"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_menubar_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("child"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("child"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_menuitem_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("child"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("child"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("child"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_tooltip_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_blank_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_toolbar_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
            bind_base_method<native_type, alias_type>(type, "validate_control", &alias_type::call_base_validate_control, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "notify_control_added", &alias_type::call_base_notify_control_added, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_removed", &alias_type::call_base_notify_control_removed, pybind11::arg("item"), pybind11::arg("index"));
            bind_base_method<native_type, alias_type>(type, "notify_control_list_cleared", &alias_type::call_base_notify_control_list_cleared);
            bind_base_method<native_type, alias_type>(type, "get_active_control_list", &alias_type::call_base_get_active_control_list);
            bind_base_method<native_type, alias_type>(type, "is_control_active", &alias_type::call_base_is_control_active, pybind11::arg("item"));
            bind_base_method<native_type, alias_type>(type, "get_managed_control_rectangle", &alias_type::call_base_get_managed_control_rectangle, pybind11::arg("item"), pybind11::arg("rectangle"));
            bind_base_method<native_type, alias_type>(type, "get_selection_index_at", &alias_type::call_base_get_selection_index_at, pybind11::arg("left"), pybind11::arg("top"), pybind11::arg("rectangle"));
        }

        template <typename native_type, typename alias_type, typename class_type>
        static void bind_toolbar_button_protected(class_type &type)
        {
            bind_base_method<native_type, alias_type>(type, "get_focus_target_count", &alias_type::call_base_get_focus_target_count);
            bind_base_method<native_type, alias_type>(type, "get_focus_target_index", &alias_type::call_base_get_focus_target_index);
            bind_base_method<native_type, alias_type>(type, "set_focus_target_index", &alias_type::call_base_set_focus_target_index, pybind11::arg("value"));
            bind_base_method<native_type, alias_type>(type, "refresh_layout", &alias_type::call_base_refresh_layout);
        }

        template <typename native_type, typename alias_type, typename class_type, typename method_owner_type, typename result_type, typename... argument_type_list, typename... attribute_type_list>
        static void bind_base_method(class_type &type, const char *name, result_type (method_owner_type::*method)(argument_type_list...), attribute_type_list &&...attribute_list)
        {
            python_protected_access::mark_method(type, name);

            type.def(name, [method, name](native_type &self, base_argument_type<argument_type_list>... argument_list)
            {
                return invoke_base_method<native_type, alias_type, result_type, decltype(method), argument_type_list...>(self, name, method, argument_list...);
            },
            std::forward<attribute_type_list>(attribute_list)...);
        }

        template <typename native_type, typename alias_type, typename class_type, typename method_owner_type, typename result_type, typename... argument_type_list, typename... attribute_type_list>
        static void bind_base_method(class_type &type, const char *name, result_type (method_owner_type::*method)(argument_type_list...) const, attribute_type_list &&...attribute_list)
        {
            python_protected_access::mark_method(type, name);

            type.def(name, [method, name](native_type &self, base_argument_type<argument_type_list>... argument_list)
            {
                return invoke_base_method<native_type, alias_type, result_type, decltype(method), argument_type_list...>(self, name, method, argument_list...);
            },
            std::forward<attribute_type_list>(attribute_list)...);
        }

        template <typename native_type, typename class_type>
        static void bind_selection(class_type &type)
        {
            type.def("is_blank_at", [](const native_type &self, double local_left, double local_top)
            {
                return self.native_type::is_blank_at(local_left, local_top);
            },
            pybind11::arg("local_left"), pybind11::arg("local_top"));

            type.def("clear_selection", [](native_type &self)
            {
                self.native_type::clear_selection();
            });
        }

        template <typename native_type, typename class_type, typename getter_type, typename setter_type = std::nullptr_t>
        static void bind_attribute(class_type &type, const char *name, getter_type getter, setter_type setter = nullptr)
        {
            std::string property_name(name);
            using value_type = std::remove_cvref_t<std::invoke_result_t<getter_type, const native_type &>>;
            auto read = [getter](native_type &self) -> pybind11::object
            {
                if constexpr(std::is_same_v<value_type, easyvrui::rectangle_t>)
                {
                    auto owner = pybind11::cast(&self, pybind11::return_value_policy::reference).template cast<std::shared_ptr<easyvrui::control>>();
                    return pybind11::cast(python_rect(owner));
                }
                else if constexpr(std::is_same_v<value_type, easyvrui::reference_object_t>)
                {
                    return python_property_binding::get_reference_value(std::invoke(getter, self));
                }
                else if constexpr(std::is_same_v<value_type, std::set<easyvrui::reference_object_type_t>>)
                {
                    return python_property_binding::encode_value(easyvrui::property_value(std::invoke(getter, self)));
                }
                else
                {
                    return pybind11::cast(std::invoke(getter, self), pybind11::return_value_policy::copy);
                }
            };

            type.def(("get_" + property_name).c_str(), read);

            if constexpr(std::is_same_v<std::remove_cvref_t<setter_type>, std::nullptr_t>)
            {
                type.def_property_readonly(name, read);
            }
            else
            {
                auto write = [setter, property_name](native_type &self, pybind11::handle value)
                {
                    auto retained = pybind11::cast(&self, pybind11::return_value_policy::reference).template cast<std::shared_ptr<native_type>>();
                    std::invoke(setter, *retained, get_value<value_type>(value, property_name));
                };

                type.def_property(name, read, write);
                type.def(("set_" + property_name).c_str(), write);
            }
        }

        template <typename native_type, typename class_type, typename event_type>
        static void bind_event(class_type &type, const char *name, event_type native_type::*member)
        {
            type.def_property(name, [member, name](native_type &self)
            {
                return python_event_binding::get_event(self, name, self.*member);
            },

            [member](native_type &self, event_type &value)
            {
                easyvrui::REQUIRE(&(self.*member) == &value, easyvrui::error_key_t::property_type_mismatch);
            },
            pybind11::return_value_policy::reference_internal);
        }

        template <typename native_type, typename class_type>
        static void bind_input(class_type &type)
        {
            python_protected_access::mark_method(type, "process_input");

            type.def("process_input", [](native_type &self, easyvrui::event_data_t &event)
            {
                python_protected_access::require_access(pybind11::cast(&self, pybind11::return_value_policy::reference), "process_input");
                easyvrui::binding_support::process_input(self, event);
            });
        }

        template <typename native_type, typename class_type>
        static void bind_input_rectangle(class_type &type)
        {
            python_protected_access::mark_method(type, "get_input_rectangle");

            type.def("get_input_rectangle", [](const native_type &self)
            {
                python_protected_access::require_access(pybind11::cast(&self, pybind11::return_value_policy::reference), "get_input_rectangle");
                return python_rect(easyvrui::binding_support::get_input_rectangle(self));
            });
        }

        template <typename native_type, typename class_type>
        static void bind_render(class_type &type)
        {
            python_protected_access::mark_method(type, "render");
            python_protected_access::mark_method(type, "render_overlay");
            python_protected_access::mark_method(type, "get_content_top");

            type.def("render", [](native_type &self, python_render_context &context)
            {
                auto &native_context = context.get_native_context(self);
                python_protected_access::require_access(pybind11::cast(&self, pybind11::return_value_policy::reference), "render");
                get_hook(self).render_base(native_context);
            });

            type.def("render_overlay", [](native_type &self, python_render_context &context)
            {
                auto &native_context = context.get_native_context(self);
                python_protected_access::require_access(pybind11::cast(&self, pybind11::return_value_policy::reference), "render_overlay");
                get_hook(self).render_overlay_base(native_context);
            });

            type.def("is_focusable", &native_type::is_focusable);

            type.def("get_content_top", [](const native_type &self)
            {
                python_protected_access::require_access(pybind11::cast(&self, pybind11::return_value_policy::reference), "get_content_top");
                return easyvrui::binding_support::get_content_top(self);
            });
        }
};