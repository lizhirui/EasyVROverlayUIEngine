#pragma once

#include "easyvrui/control/control_collection.h"
#include <pybind11/pybind11.h>
#include <pybind11/trampoline_self_life_support.h>
#include <cstddef>
#include <memory>
#include <utility>

template <typename base_type = easyvrui::control_collection>
class python_control_collection_trampoline : public base_type, public pybind11::trampoline_self_life_support
{
    protected:
        void notify_control_added(easyvrui::control &item, size_t index) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "notify_control_added");

            if(callback)
            {
                callback(pybind11::cast(&item, pybind11::return_value_policy::reference), index);
                return;
            }

            base_type::notify_control_added(item, index);
        }

        void notify_control_removed(easyvrui::control &item, size_t index, bool clearing) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "notify_control_removed");

            if(callback)
            {
                callback(pybind11::cast(&item, pybind11::return_value_policy::reference), index, clearing);
                return;
            }

            base_type::notify_control_removed(item, index, clearing);
        }

    public:
        using base_type::base_type;

        void insert(size_t index, easyvrui::control &item) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "insert");

            if(callback)
            {
                callback(index, pybind11::cast(&item, pybind11::return_value_policy::reference));
                return;
            }

            base_type::insert(index, item);
        }

        void insert(size_t index, std::shared_ptr<easyvrui::control> item) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "insert");

            if(callback)
            {
                callback(index, pybind11::cast(item));
                return;
            }

            base_type::insert(index, std::move(item));
        }

        std::shared_ptr<easyvrui::control> remove(size_t index) override
        {
            PYBIND11_OVERRIDE(std::shared_ptr<easyvrui::control>, base_type, remove, index);
        }

        void clear() override
        {
            PYBIND11_OVERRIDE(void, base_type, clear);
        }

        easyvrui::container_control &call_base_get_owner() const
        {
            return base_type::get_owner();
        }

        void call_base_release_control_list() noexcept
        {
            base_type::release_control_list();
        }

        void call_base_notify_control_added(easyvrui::control &item, size_t index)
        {
            base_type::notify_control_added(item, index);
        }

        void call_base_notify_control_removed(easyvrui::control &item, size_t index, bool clearing)
        {
            base_type::notify_control_removed(item, index, clearing);
        }
};