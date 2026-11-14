#pragma once

#include "python_control_trampoline.h"
#include "easyvr/control/selection_control.h"
#include <pybind11/pybind11.h>
#include <type_traits>

template <typename base_type>
class python_selection_trampoline : public python_control_trampoline<base_type>
{
    public:
        explicit python_selection_trampoline(const std::u32string &name) : python_control_trampoline<base_type>(name)
        {
        }

        bool is_blank_at(double local_left, double local_top) const override
        {
            PYBIND11_OVERRIDE(bool, base_type, is_blank_at, local_left, local_top);
        }

        void clear_selection() override
        {
            if constexpr(std::is_same_v<base_type, easyvr::selection_control>)
            {
                PYBIND11_OVERRIDE_PURE(void, base_type, clear_selection);
            }
            else
            {
                PYBIND11_OVERRIDE(void, base_type, clear_selection);
            }
        }
};