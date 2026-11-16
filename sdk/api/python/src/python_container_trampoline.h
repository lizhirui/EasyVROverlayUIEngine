#pragma once

#include "python_control_trampoline.h"
#include "easyvrui/control/container_control.h"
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

template <typename base_type = easyvrui::container_control>
class python_container_trampoline : public python_control_trampoline<base_type>
{
    private:
        using control_list_type = std::conditional_t<std::is_base_of_v<easyvrui::tabcontrol, base_type>, easyvrui::tabpage_collection, easyvrui::control_collection>;

    protected:
        void validate_control(const easyvrui::control &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "validate_control");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item));
                return;
            }

            base_type::validate_control(item);
        }

        void notify_control_added(easyvrui::control &item, std::size_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_added");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item), this->convert_override_argument(index));
                return;
            }

            base_type::notify_control_added(item, index);
        }

        void notify_control_removed(easyvrui::control &item, std::size_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_removed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item), this->convert_override_argument(index));
                return;
            }

            base_type::notify_control_removed(item, index);
        }

        void notify_control_list_cleared() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_control_list_cleared");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::notify_control_list_cleared();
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

        std::optional<easyvrui::rectangle_t> get_managed_control_rectangle(const easyvrui::control &item, const easyvrui::rectangle_t &rectangle) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_managed_control_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::optional<easyvrui::rectangle_t>>(python_override_callback(this->convert_override_argument(item), this->convert_override_argument(rectangle)));
            }

            return base_type::get_managed_control_rectangle(item, rectangle);
        }

        std::optional<int64_t> get_selection_index_at(double left, double top, const easyvrui::rectangle_t &rectangle) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selection_index_at");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::optional<int64_t>>(python_override_callback(this->convert_override_argument(left), this->convert_override_argument(top), this->convert_override_argument(rectangle)));
            }

            return base_type::get_selection_index_at(left, top, rectangle);
        }

    public:
        using python_control_trampoline<base_type>::python_control_trampoline;

        control_list_type &get_control_list() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_control_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                decltype(auto) result = python_override_result.template cast<control_list_type &>();
                this->retain_override_result(static_cast<const base_type &>(*this), "get_control_list", python_override_result);
                return result;
            }

            return base_type::get_control_list();
        }

        const control_list_type &get_control_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_control_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                decltype(auto) result = python_override_result.template cast<const control_list_type &>();
                this->retain_override_result(static_cast<const base_type &>(*this), "get_control_list_const", python_override_result);
                return result;
            }

            return base_type::get_control_list();
        }

        std::vector<easyvrui::control *> get_active_item_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_active_item_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto result = this->template convert_override_value<std::vector<easyvrui::control *>>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_active_item_list_const", python_override_result);
                return result;
            }

            return base_type::get_active_item_list();
        }

        void call_base_validate_control(const easyvrui::control &item) const
        {
            base_type::validate_control(item);
        }

        void call_base_notify_control_added(easyvrui::control &item, std::size_t index)
        {
            base_type::notify_control_added(item, index);
        }

        void call_base_notify_control_removed(easyvrui::control &item, std::size_t index)
        {
            base_type::notify_control_removed(item, index);
        }

        void call_base_notify_control_list_cleared()
        {
            base_type::notify_control_list_cleared();
        }

        std::vector<easyvrui::control *> call_base_get_active_control_list() const
        {
            return base_type::get_active_control_list();
        }

        bool call_base_is_control_active(const easyvrui::control &item) const
        {
            return base_type::is_control_active(item);
        }

        std::optional<easyvrui::rectangle_t> call_base_get_managed_control_rectangle(const easyvrui::control &item, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_managed_control_rectangle(item, rectangle);
        }

        std::optional<int64_t> call_base_get_selection_index_at(double left, double top, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_selection_index_at(left, top, rectangle);
        }
};