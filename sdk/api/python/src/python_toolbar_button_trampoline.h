#pragma once

#include "python_button_trampoline.h"
#include "easyvrui/control/toolbar_button.h"
#include "drawing_image.h"
#include <pybind11/pybind11.h>
#include <memory>
#include <string>

template <typename base_type>
class python_toolbar_button_trampoline : public python_button_trampoline<base_type>
{
    private:
        mutable std::shared_ptr<const drawing_image> icon_cache;
        mutable std::u32string tooltip_text_cache;

    public:
        explicit python_toolbar_button_trampoline(const std::u32string &name) : python_button_trampoline<base_type>(name)
        {
        }

        const std::shared_ptr<const drawing_image> &get_icon() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_icon");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                icon_cache = callback().template cast<std::shared_ptr<const drawing_image>>();
                return icon_cache;
            }

            return base_type::get_icon();
        }

        void set_icon(std::shared_ptr<const drawing_image> value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_icon, value);
        }

        bool get_separator() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_separator);
        }

        void set_separator(bool value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_separator, value);
        }

        const std::u32string &get_tooltip_text() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tooltip_text");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                tooltip_text_cache = callback().template cast<std::u32string>();
                return tooltip_text_cache;
            }

            return base_type::get_tooltip_text();
        }

        void set_tooltip_text(const std::u32string &value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_tooltip_text, value);
        }
};