#pragma once

#include "python_container_trampoline.h"
#include "easyvrui/control/splitter.h"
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

template <typename base_type = easyvrui::splitter>
class python_splitter_trampoline : public python_container_trampoline<base_type>
{
    private:
        mutable std::u32string get_orientation_override_value{};

    protected:
        void validate_control(const easyvrui::control &child) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "validate_control");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(child));
                return;
            }

            base_type::validate_control(child);
        }

        std::optional<easyvrui::rectangle_t> get_managed_control_rectangle(const easyvrui::control &child, const easyvrui::rectangle_t &rectangle) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_managed_control_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::optional<easyvrui::rectangle_t>>(python_override_callback(this->convert_override_argument(child), this->convert_override_argument(rectangle)));
            }

            return base_type::get_managed_control_rectangle(child, rectangle);
        }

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
        using python_container_trampoline<base_type>::python_container_trampoline;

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

        void set_orientation(const std::u32string &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_orientation");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_orientation(value);
        }

        double get_split_position() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_split_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_split_position();
        }

        void set_split_position(double value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_split_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_split_position(value);
        }

        void call_base_validate_control(const easyvrui::control &child) const
        {
            base_type::validate_control(child);
        }

        std::optional<easyvrui::rectangle_t> call_base_get_managed_control_rectangle(const easyvrui::control &child, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_managed_control_rectangle(child, rectangle);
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