#pragma once

#include "python_menu_container_trampoline.h"
#include "easyvrui/control/menubar.h"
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

template <typename base_type = easyvrui::menubar>
class python_menubar_trampoline : public python_menu_container_trampoline<base_type>
{
    private:
        mutable easyvrui::font_t get_font_override_value{};

    protected:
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
        using python_menu_container_trampoline<base_type>::python_menu_container_trampoline;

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

        const easyvrui::font_t &get_font() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_font_override_value = this->template convert_override_value<easyvrui::font_t>(python_override_result);
                return get_font_override_value;
            }

            return base_type::get_font();
        }

        void set_font(const easyvrui::font_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_font(value);
        }

        uint64_t get_row_height() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_row_height");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_row_height();
        }

        void set_row_height(uint64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_row_height");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_row_height(value);
        }

        bool get_is_open() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_is_open");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_is_open();
        }

        bool get_is_submenu_open(const easyvrui::menuitem &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_is_submenu_open");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(item)));
            }

            return base_type::get_is_submenu_open(item);
        }

        easyvrui::render_rectangle_t get_item_rectangle(const easyvrui::menuitem &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_item_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::render_rectangle_t>(python_override_callback(this->convert_override_argument(item)));
            }

            return base_type::get_item_rectangle(item);
        }

        easyvrui::render_rectangle_t get_popup_rectangle(const easyvrui::menuitem &item) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_popup_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::render_rectangle_t>(python_override_callback(this->convert_override_argument(item)));
            }

            return base_type::get_popup_rectangle(item);
        }

        easyvrui::menuitem *get_item_at(double left, double top) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_item_at");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback(this->convert_override_argument(left), this->convert_override_argument(top));
                auto result = this->template convert_override_value<easyvrui::menuitem *>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_item_at_const", python_override_result);
                return result;
            }

            return base_type::get_item_at(left, top);
        }

        bool contains_point(double left, double top) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "contains_point");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(left), this->convert_override_argument(top)));
            }

            return base_type::contains_point(left, top);
        }

        void open() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "open");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::open();
        }

        void close(bool restore_focus) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "close");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(restore_focus));
                return;
            }

            base_type::close(restore_focus);
        }

        void invoke_item(easyvrui::menuitem &item) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "invoke_item");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item));
                return;
            }

            base_type::invoke_item(item);
        }

        void hover_item(easyvrui::menuitem &item) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "hover_item");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(item));
                return;
            }

            base_type::hover_item(item);
        }

        bool handle_key(const std::u32string &key, bool shift, bool ctrl, bool alt, bool meta) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "handle_key");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(key), this->convert_override_argument(shift), this->convert_override_argument(ctrl), this->convert_override_argument(alt), this->convert_override_argument(meta)));
            }

            return base_type::handle_key(key, shift, ctrl, alt, meta);
        }

        void notify_structure_changed() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_structure_changed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::notify_structure_changed();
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

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }

        void call_base_render_overlay(easyvrui::render_context &context) const
        {
            base_type::render_overlay(context);
        }
};