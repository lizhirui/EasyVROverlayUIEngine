#pragma once

#include "python_control_trampoline.h"
#include "easyvrui/control/image.h"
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

template <typename base_type = easyvrui::image>
class python_image_trampoline : public python_control_trampoline<base_type>
{
    private:
        mutable std::shared_ptr<const drawing_image> get_source_override_value{};
        mutable std::u32string get_stretch_mode_override_value{};

    protected:
        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_control_trampoline<base_type>::python_control_trampoline;

        const std::shared_ptr<const drawing_image> &get_source() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_source");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_source_override_value = this->template convert_override_value<std::shared_ptr<const drawing_image>>(python_override_result);
                return get_source_override_value;
            }

            return base_type::get_source();
        }

        void set_source(std::shared_ptr<const drawing_image> value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_source");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_source(value);
        }

        const std::u32string &get_stretch_mode() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_stretch_mode");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_stretch_mode_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_stretch_mode_override_value;
            }

            return base_type::get_stretch_mode();
        }

        void set_stretch_mode(const std::u32string &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_stretch_mode");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_stretch_mode(value);
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};