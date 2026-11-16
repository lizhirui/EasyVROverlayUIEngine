#pragma once

#include "python_control_trampoline.h"
#include "easyvrui/control/slider.h"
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

template <typename base_type = easyvrui::slider>
class python_slider_trampoline : public python_control_trampoline<base_type>
{
    private:
        mutable std::u32string get_orientation_override_value{};

    protected:
        void process_input(easyvrui::event_data_t &event) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "process_input");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto copied = python_event_binding::copy_event(event);

                try
                {
                    python_override_callback(copied);
                }
                catch(...)
                {
                    python_event_binding::sync_event(event, copied);
                    throw;
                }

                python_event_binding::sync_event(event, copied);
                return;
            }

            base_type::process_input(event);
        }

        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_control_trampoline<base_type>::python_control_trampoline;

        bool is_focusable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "is_focusable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::is_focusable();
        }

        int64_t get_minimum() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_minimum");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<int64_t>(python_override_callback());
            }

            return base_type::get_minimum();
        }

        void set_minimum(int64_t next) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_minimum");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(next));
                return;
            }

            base_type::set_minimum(next);
        }

        int64_t get_maximum() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_maximum");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<int64_t>(python_override_callback());
            }

            return base_type::get_maximum();
        }

        void set_maximum(int64_t next) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_maximum");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(next));
                return;
            }

            base_type::set_maximum(next);
        }

        int64_t get_value() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_value");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<int64_t>(python_override_callback());
            }

            return base_type::get_value();
        }

        void set_value(int64_t next) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_value");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(next));
                return;
            }

            base_type::set_value(next);
        }

        const std::u32string &get_orientation() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_orientation");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_orientation_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_orientation_override_value;
            }

            return base_type::get_orientation();
        }

        void set_orientation(const std::u32string &next) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_orientation");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(next));
                return;
            }

            base_type::set_orientation(next);
        }

        void call_base_process_input(easyvrui::event_data_t &event)
        {
            base_type::process_input(event);
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};