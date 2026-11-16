#pragma once

#include "python_text_control_trampoline.h"
#include "easyvrui/control/selection_control.h"
#include "easyvrui/control/menu_container.h"
#include "easyvrui/control/tabcontrol.h"
#include "drawing_image.h"
#include <pybind11/pybind11.h>
#include <pybind11/functional.h>
#include <pybind11/stl.h>
#include <pybind11/trampoline_self_life_support.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

template <typename base_type = easyvrui::selection_control>
class python_selection_trampoline : public python_text_control_trampoline<base_type>
{
    public:
        using python_text_control_trampoline<base_type>::python_text_control_trampoline;

        bool get_clear_selection_on_blank_click() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_clear_selection_on_blank_click");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_clear_selection_on_blank_click();
        }

        void set_clear_selection_on_blank_click(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_clear_selection_on_blank_click");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_clear_selection_on_blank_click(value);
        }

        bool is_blank_at(double local_left, double local_top) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "is_blank_at");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(local_left), this->convert_override_argument(local_top)));
            }

            return base_type::is_blank_at(local_left, local_top);
        }

        void clear_selection() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "clear_selection");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            if constexpr(std::is_same_v<base_type, easyvrui::selection_control>)
            {
                easyvrui::fail(easyvrui::error_key_t::operation_failed);
            }
            else
            {
                base_type::clear_selection();
            }
        }
};