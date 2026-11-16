#pragma once

#include "python_text_control_trampoline.h"
#include "easyvrui/control/numericupdown.h"
#include <pybind11/pybind11.h>
#include <cstddef>
#include <cstdint>
#include <string>

template <typename base_type>
class python_numericupdown_trampoline : public python_text_control_trampoline<base_type>
{
    protected:
        std::size_t get_focus_target_count() const override
        {
            PYBIND11_OVERRIDE(std::size_t, base_type, get_focus_target_count);
        }

        std::size_t get_focus_target_at(double left, double top) const override
        {
            PYBIND11_OVERRIDE(std::size_t, base_type, get_focus_target_at, left, top);
        }

    public:
        explicit python_numericupdown_trampoline(const std::u32string &name) : python_text_control_trampoline<base_type>(name)
        {
        }

        double get_value() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_value);
        }

        void set_value(double next) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_value, next);
        }

        double get_minimum() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_minimum);
        }

        void set_minimum(double next) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_minimum, next);
        }

        double get_maximum() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_maximum);
        }

        void set_maximum(double next) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_maximum, next);
        }

        double get_step() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_step);
        }

        void set_step(double next) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_step, next);
        }

        uint32_t get_decimal_places() const override
        {
            PYBIND11_OVERRIDE(uint32_t, base_type, get_decimal_places);
        }

        void set_decimal_places(uint32_t next) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_decimal_places, next);
        }

        std::size_t call_base_get_focus_target_count() const
        {
            return base_type::get_focus_target_count();
        }

        std::size_t call_base_get_focus_target_at(double left, double top) const
        {
            return base_type::get_focus_target_at(left, top);
        }
};