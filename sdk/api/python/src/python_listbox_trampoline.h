#pragma once

#include "python_item_control_trampoline.h"
#include "easyvrui/control/listbox.h"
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

template <typename base_type = easyvrui::listbox>
class python_listbox_trampoline : public python_item_control_trampoline<base_type>
{
    protected:
        void refresh_layout() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "refresh_layout");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::refresh_layout();
        }

        uint64_t get_maximum_scroll_offset() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_maximum_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_maximum_scroll_offset();
        }

        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_item_control_trampoline<base_type>::python_item_control_trampoline;

        bool is_blank_at(double local_left, double local_top) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "is_blank_at");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(local_left), this->convert_override_argument(local_top)));
            }

            return base_type::is_blank_at(local_left, local_top);
        }

        void end_scrollbar_drag() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "end_scrollbar_drag");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::end_scrollbar_drag();
        }

        bool get_vertical_scrollbar_visible() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_vertical_scrollbar_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_vertical_scrollbar_visible();
        }

        bool is_scrollbar_at(double local_x, double local_y) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "is_scrollbar_at");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(local_x), this->convert_override_argument(local_y)));
            }

            return base_type::is_scrollbar_at(local_x, local_y);
        }

        bool begin_scrollbar_drag(double local_x, double local_y) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "begin_scrollbar_drag");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(local_x), this->convert_override_argument(local_y)));
            }

            return base_type::begin_scrollbar_drag(local_x, local_y);
        }

        void update_scrollbar_drag(double local_x, double local_y) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "update_scrollbar_drag");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(local_x), this->convert_override_argument(local_y));
                return;
            }

            base_type::update_scrollbar_drag(local_x, local_y);
        }

        void set_visible(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_visible(value);
        }

        void set_enabled(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_enabled");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_enabled(value);
        }

        void call_base_refresh_layout()
        {
            base_type::refresh_layout();
        }

        uint64_t call_base_get_maximum_scroll_offset() const
        {
            return base_type::get_maximum_scroll_offset();
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};