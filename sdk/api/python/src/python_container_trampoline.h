#pragma once

#include "python_control_trampoline.h"
#include "python_rect.h"
#include "easyvr/common/value.h"
#include "easyvr/control/container_control.h"
#include "easyvr/control/control.h"
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <optional>
#include <vector>

template <typename base_type>
class python_container_trampoline : public python_control_trampoline<base_type>
{
    protected:
        std::optional<easyvr::rectangle_t> get_managed_child_rectangle(const easyvr::control &child, const easyvr::rectangle_t &rectangle) const override
        {
            pybind11::gil_scoped_acquire lock;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "get_managed_child_rectangle");

            if(callback)
            {
                auto result = callback(pybind11::cast(&child, pybind11::return_value_policy::reference), python_rect(rectangle));
                return result.is_none() ? std::nullopt : std::optional<easyvr::rectangle_t>(result.template cast<python_rect>().get_value());
            }

            return base_type::get_managed_child_rectangle(child, rectangle);
        }

    public:
        using python_control_trampoline<base_type>::python_control_trampoline;

        std::vector<easyvr::control *> get_child_list() const override
        {
            PYBIND11_OVERRIDE(std::vector<easyvr::control *>, base_type, get_child_list);
        }

        std::vector<easyvr::control *> get_active_child_list() const override
        {
            PYBIND11_OVERRIDE(std::vector<easyvr::control *>, base_type, get_active_child_list);
        }

        bool is_child_active(const easyvr::control &child) const override
        {
            PYBIND11_OVERRIDE(bool, base_type, is_child_active, child);
        }
};