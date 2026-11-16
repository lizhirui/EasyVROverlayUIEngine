#pragma once

#include "python_menu_container_trampoline.h"
#include "easyvrui/control/menuitem.h"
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

template <typename base_type = easyvrui::menuitem>
class python_menuitem_trampoline : public python_menu_container_trampoline<base_type>
{
    private:
        mutable std::u32string get_text_override_value{};
        mutable std::shared_ptr<const drawing_image> get_icon_override_value{};
        mutable std::u32string get_shortcut_override_value{};

    public:
        using python_menu_container_trampoline<base_type>::python_menu_container_trampoline;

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

        const std::shared_ptr<const drawing_image> &get_icon() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_icon");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_icon_override_value = this->template convert_override_value<std::shared_ptr<const drawing_image>>(python_override_result);
                return get_icon_override_value;
            }

            return base_type::get_icon();
        }

        void set_icon(std::shared_ptr<const drawing_image> value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_icon");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_icon(value);
        }

        const std::u32string &get_shortcut() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_shortcut");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_shortcut_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_shortcut_override_value;
            }

            return base_type::get_shortcut();
        }

        void set_shortcut(const std::u32string &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_shortcut");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_shortcut(value);
        }

        bool get_checkable() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_checkable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_checkable();
        }

        void set_checkable(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_checkable");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_checkable(value);
        }

        bool get_checked() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_checked");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_checked();
        }

        void set_checked(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_checked");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_checked(value);
        }

        bool get_separator() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_separator");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_separator();
        }

        void set_separator(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_separator");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_separator(value);
        }
};