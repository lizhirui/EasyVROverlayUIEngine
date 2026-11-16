#pragma once

#include "python_text_control_trampoline.h"
#include "easyvrui/control/button.h"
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

template <typename base_type = easyvrui::button>
class python_button_trampoline : public python_text_control_trampoline<base_type>
{
    private:
        mutable std::u32string get_text_override_value{};

    protected:
        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_text_control_trampoline<base_type>::python_text_control_trampoline;

        bool is_focusable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "is_focusable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::is_focusable();
        }

        const std::u32string &get_text() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_text");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_text_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_text_override_value;
            }

            return base_type::get_text();
        }

        void set_text(const std::u32string &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_text");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_text(value);
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};