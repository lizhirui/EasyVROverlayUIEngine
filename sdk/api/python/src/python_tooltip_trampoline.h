#pragma once

#include "python_text_control_trampoline.h"
#include "easyvrui/control/tooltip.h"
#include "easyvrui/control/control.h"
#include <pybind11/pybind11.h>
#include <string>

template <typename base_type>
class python_tooltip_trampoline : public python_text_control_trampoline<base_type>
{
    private:
        mutable std::u32string text_cache;

    public:
        explicit python_tooltip_trampoline(const std::u32string &name) : python_text_control_trampoline<base_type>(name)
        {
        }

        easyvrui::control *get_target() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_target");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto result = this->template convert_override_value<easyvrui::control *>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_target_const", python_override_result);
                return result;
            }

            return base_type::get_target();
        }

        void set_target(easyvrui::control *value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_target, value);
        }

        const std::u32string &get_text() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_text");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                text_cache = callback().template cast<std::u32string>();
                return text_cache;
            }

            return base_type::get_text();
        }

        void set_text(const std::u32string &value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_text, value);
        }
};