#pragma once

#include "python_event_binding.h"
#include "python_render_context.h"
#include "easyvr/control/container_control.h"
#include "easyvr/control/control.h"
#include "easyvr/control/control_base.h"
#include "easyvr/control/item_control.h"
#include "easyvr/control/property.h"
#include "easyvr/control/text_control.h"
#include "easyvr/render/render_context.h"
#include <pybind11/pybind11.h>
#include <pybind11/trampoline_self_life_support.h>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

template <typename base_type>
class python_control_trampoline : public base_type, public pybind11::trampoline_self_life_support
{
    private:
        static std::u32string get_type_name()
        {
            if constexpr(std::is_same_v<base_type, easyvr::text_control>)
            {
                return U"text_control";
            }
            else if constexpr(std::is_same_v<base_type, easyvr::item_control>)
            {
                return U"item_control";
            }
            else
            {
                return U"container_control";
            }
        }

        bool invoke_render(const char *name, easyvr::render_context &context) const
        {
            pybind11::gil_scoped_acquire lock;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), name);

            if(!callback)
            {
                return false;
            }

            auto view = std::make_shared<python_render_context>(context, *this);

            try
            {
                callback(view);
                view->close_context();
            }
            catch(...)
            {
                view->close_context();
                throw;
            }

            return true;
        }

    public:
        explicit python_control_trampoline(const std::u32string &name)
        requires(std::is_constructible_v<base_type, const std::u32string &>)

        : base_type(name)
        {
        }

        explicit python_control_trampoline(const std::u32string &name)
        requires(!std::is_constructible_v<base_type, const std::u32string &>)

        : base_type(name, get_type_name())
        {
        }

        void render(easyvr::render_context &context) const override
        {
            if(!invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

        void render_overlay(easyvr::render_context &context) const override
        {
            if(!invoke_render("render_overlay", context))
            {
                base_type::render_overlay(context);
            }
        }

        bool is_focusable() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, is_focusable);
        }

        double get_content_top() const override
        {
            PYBIND11_OVERRIDE(double, base_type, get_content_top);
        }

        void process_input(easyvr::event_data_t &event) override
        {
            pybind11::gil_scoped_acquire lock;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "process_input");

            if(callback)
            {
                auto copy = python_event_binding::copy_event(event);
                callback(copy);
                python_event_binding::sync_event(event, copy);
                return;
            }

            base_type::process_input(event);
        }

        void get_property_container(easyvr::property_container &result) const override
        {
            pybind11::gil_scoped_acquire lock;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "get_property_container");

            if(callback)
            {
                auto copy = std::make_shared<easyvr::property_container>(result);
                callback(copy);
                result = std::move(*copy);
                return;
            }

            base_type::get_property_container(result);
        }

        void set_property_container(const easyvr::property_container &value_list, easyvr::property_error_list_t *error_list = nullptr) override
        {
            pybind11::gil_scoped_acquire lock;
            auto callback = pybind11::get_override(static_cast<const base_type *>(this), "set_property_container");

            if(callback)
            {
                callback(value_list);
                return;
            }

            base_type::set_property_container(value_list, error_list);
        }
};