#pragma once

#include "python_event_binding.h"
#include "python_override_support.h"
#include "easyvrui/control/control_base.h"
#include <pybind11/functional.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/trampoline_self_life_support.h>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>

template <typename base_type = easyvrui::control_base>
class python_control_base_trampoline : public base_type, public pybind11::trampoline_self_life_support, protected python_override_support
{
    private:
        mutable std::u32string get_name_override_value{};
        mutable std::u32string tag_cache;
        mutable std::u32string get_type_override_value{};

    protected:
        void process_input(easyvrui::control_input_event_args_t &event) override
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

    public:
        python_control_base_trampoline(const std::u32string &name, const std::u32string &type) : base_type(name, type)
        {
        }

        uint64_t get_id() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_id");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_id();
        }

        easyvrui::control_base *get_parent() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_parent");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto result = this->template convert_override_value<easyvrui::control_base *>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_parent_const", python_override_result);
                return result;
            }

            return base_type::get_parent();
        }

        bool get_disposed() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_disposed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_disposed();
        }

        void invalidate() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "invalidate");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::invalidate();
        }

        void dispose() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "dispose");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::dispose();
        }

        void begin_invoke(std::function<void()> callback) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "begin_invoke");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(callback));
                return;
            }

            base_type::begin_invoke(callback);
        }

        const std::u32string &get_tag() const override
        {
            auto scope = this->get_override_scope(static_cast<const base_type *>(this), "get_tag");
            const auto &callback = scope.get_callback();

            if(callback)
            {
                tag_cache = this->template convert_override_value<std::u32string>(callback());
                return tag_cache;
            }

            return base_type::get_tag();
        }

        const std::u32string &get_name() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_name");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_name_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_name_override_value;
            }

            return base_type::get_name();
        }

        const std::u32string &get_type() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_type");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_type_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_type_override_value;
            }

            return base_type::get_type();
        }
};