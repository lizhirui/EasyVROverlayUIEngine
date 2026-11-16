#pragma once

#include "python_control_collection_trampoline.h"
#include "easyvrui/control/tabpage.h"
#include "easyvrui/control/tabpage_collection.h"
#include <pybind11/pybind11.h>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>

template <typename base_type = easyvrui::tabpage_collection>
class python_tabpage_collection_trampoline : public python_control_collection_trampoline<base_type>
{
    public:
        using python_control_collection_trampoline<base_type>::python_control_collection_trampoline;
        using python_control_collection_trampoline<base_type>::insert;
        using base_type::add;
        using base_type::set_text;

        void insert(size_t index, easyvrui::control &page, const std::u32string &text) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "insert");

            if(callback)
            {
                callback(index, pybind11::cast(&page, pybind11::return_value_policy::reference), text);
                return;
            }

            base_type::insert(index, page, text);
        }

        void insert(size_t index, std::shared_ptr<easyvrui::control> page, const std::u32string &text) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "insert");

            if(callback)
            {
                callback(index, pybind11::cast(page), text);
                return;
            }

            base_type::insert(index, std::move(page), text);
        }

        void add(easyvrui::control &page, const std::u32string &text) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "add");

            if(callback)
            {
                callback(pybind11::cast(&page, pybind11::return_value_policy::reference), text);
                return;
            }

            base_type::add(page, text);
        }

        void add(std::shared_ptr<easyvrui::control> page, const std::u32string &text) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "add");

            if(callback)
            {
                callback(pybind11::cast(page), text);
                return;
            }

            base_type::add(std::move(page), text);
        }

        void set_text(size_t index, const std::u32string &text) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_text, index, text);
        }

        void set_text(easyvrui::tabpage &page, const std::u32string &text) override
        {
            pybind11::gil_scoped_acquire gil;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "set_text");

            if(callback)
            {
                callback(pybind11::cast(&page, pybind11::return_value_policy::reference), text);
                return;
            }

            base_type::set_text(page, text);
        }
};