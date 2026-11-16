#pragma once

#include "python_control_trampoline.h"
#include "easyvrui/control/text_control.h"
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

template <typename base_type = easyvrui::text_control>
class python_text_control_trampoline : public python_control_trampoline<base_type>
{
    private:
        mutable easyvrui::font_t get_font_override_value{};

    public:
        using python_control_trampoline<base_type>::python_control_trampoline;

        uint32_t get_foreground_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_foreground_color();
        }

        void set_foreground_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_foreground_color(value);
        }

        const easyvrui::font_t &get_font() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_font_override_value = this->template convert_override_value<easyvrui::font_t>(python_override_result);
                return get_font_override_value;
            }

            return base_type::get_font();
        }

        void set_font(const easyvrui::font_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_font(value);
        }
};