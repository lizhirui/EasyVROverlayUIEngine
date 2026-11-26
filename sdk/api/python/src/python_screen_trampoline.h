#pragma once

#include "python_control_trampoline.h"
#include "easyvrui/control/screen.h"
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

template <typename base_type = easyvrui::screen>
class python_screen_trampoline : public python_control_trampoline<base_type>
{
    protected:
        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_control_trampoline<base_type>::python_control_trampoline;

        double get_capture_frame_rate() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_capture_frame_rate);
        }

        double get_render_frame_rate() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_render_frame_rate);
        }

        uint64_t get_screen_id() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_screen_id");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_screen_id();
        }

        void set_screen_id(uint64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_screen_id");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_screen_id(value);
        }

        bool get_screen_available() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_screen_available");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_screen_available();
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};