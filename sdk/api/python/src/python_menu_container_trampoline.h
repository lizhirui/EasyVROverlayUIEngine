#pragma once

#include "python_container_trampoline.h"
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

template <typename base_type = easyvrui::menu_container>
class python_menu_container_trampoline : public python_container_trampoline<base_type>
{
    protected:
        void validate_control(const easyvrui::control &child) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "validate_control");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(child));
                return;
            }

            base_type::validate_control(child);
        }

        void notify_control_added(easyvrui::control &child, std::size_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_added");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(child), this->convert_override_argument(index));
                return;
            }

            base_type::notify_control_added(child, index);
        }

        void notify_control_removed(easyvrui::control &child, std::size_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_removed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(child), this->convert_override_argument(index));
                return;
            }

            base_type::notify_control_removed(child, index);
        }

        std::optional<easyvrui::rectangle_t> get_managed_control_rectangle(const easyvrui::control &child, const easyvrui::rectangle_t &rectangle) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_managed_control_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::optional<easyvrui::rectangle_t>>(python_override_callback(this->convert_override_argument(child), this->convert_override_argument(rectangle)));
            }

            return base_type::get_managed_control_rectangle(child, rectangle);
        }

        std::vector<easyvrui::control *> get_active_control_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_active_control_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto result = this->template convert_override_value<std::vector<easyvrui::control *>>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_active_control_list_const", python_override_result);
                return result;
            }

            return base_type::get_active_control_list();
        }

        bool is_control_active(const easyvrui::control &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "is_control_active");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(item)));
            }

            return base_type::is_control_active(item);
        }

        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

        void render_overlay(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render_overlay", context))
            {
                base_type::render_overlay(context);
            }
        }

    public:
        using python_container_trampoline<base_type>::python_container_trampoline;

        easyvrui::menubar *get_menubar() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_menubar");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto result = this->template convert_override_value<easyvrui::menubar *>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_menubar_const", python_override_result);
                return result;
            }

            return base_type::get_menubar();
        }

        void call_base_validate_control(const easyvrui::control &child) const
        {
            base_type::validate_control(child);
        }

        void call_base_notify_control_added(easyvrui::control &child, std::size_t index)
        {
            base_type::notify_control_added(child, index);
        }

        void call_base_notify_control_removed(easyvrui::control &child, std::size_t index)
        {
            base_type::notify_control_removed(child, index);
        }

        std::optional<easyvrui::rectangle_t> call_base_get_managed_control_rectangle(const easyvrui::control &child, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_managed_control_rectangle(child, rectangle);
        }

        std::vector<easyvrui::control *> call_base_get_active_control_list() const
        {
            return base_type::get_active_control_list();
        }

        bool call_base_is_control_active(const easyvrui::control &item) const
        {
            return base_type::is_control_active(item);
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }

        void call_base_render_overlay(easyvrui::render_context &context) const
        {
            base_type::render_overlay(context);
        }
};