#pragma once

#include "python_container_trampoline.h"
#include "easyvrui/control/toolbar.h"
#include "easyvrui/control/control.h"
#include <pybind11/pybind11.h>
#include <cstddef>
#include <string>

template <typename base_type>
class python_toolbar_trampoline : public python_container_trampoline<base_type>
{
    protected:
        void validate_control(const easyvrui::control &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "validate_control");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                callback(pybind11::cast(&item, pybind11::return_value_policy::reference));
                return;
            }

            base_type::validate_control(item);
        }

    public:
        explicit python_toolbar_trampoline(const std::u32string &name) : python_container_trampoline<base_type>(name)
        {
        }

        std::size_t get_tool_size() const override
        {
            PYBIND11_OVERRIDE(std::size_t, base_type, get_tool_size);
        }

        void set_tool_size(std::size_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_tool_size, value);
        }

        double get_spacing() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_spacing);
        }

        void set_spacing(double value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_spacing, value);
        }

        void call_base_validate_control(const easyvrui::control &item) const
        {
            base_type::validate_control(item);
        }
};