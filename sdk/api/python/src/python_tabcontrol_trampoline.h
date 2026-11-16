#pragma once

#include "python_container_trampoline.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/menu_container.h"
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

template <typename base_type = easyvrui::tabcontrol>
class python_tabcontrol_trampoline : public python_container_trampoline<base_type>
{
    private:
        mutable easyvrui::font_t get_tab_font_override_value{};

    protected:
        easyvrui::tabpage_collection &get_control_list() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_control_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                decltype(auto) result = python_override_result.template cast<easyvrui::tabpage_collection &>();
                this->retain_override_result(static_cast<const base_type &>(*this), "get_control_list", python_override_result);
                return result;
            }

            return base_type::get_control_list();
        }

        const easyvrui::tabpage_collection &get_control_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_control_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                decltype(auto) result = python_override_result.template cast<const easyvrui::tabpage_collection &>();
                this->retain_override_result(static_cast<const base_type &>(*this), "get_control_list_const", python_override_result);
                return result;
            }

            return base_type::get_control_list();
        }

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

        void notify_selected_index(int64_t previous) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_selected_index");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(previous));
                return;
            }

            base_type::notify_selected_index(previous);
        }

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

        std::size_t get_focus_target_count() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_focus_target_count");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::size_t>(python_override_callback());
            }

            return base_type::get_focus_target_count();
        }

        std::size_t get_focus_target_at(double left, double top) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_focus_target_at");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::size_t>(python_override_callback(this->convert_override_argument(left), this->convert_override_argument(top)));
            }

            return base_type::get_focus_target_at(left, top);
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

        void process_input(easyvrui::event_data_t &event) override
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

        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_container_trampoline<base_type>::python_container_trampoline;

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

        int64_t get_selected_index() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_index");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<int64_t>(python_override_callback());
            }

            return base_type::get_selected_index();
        }

        void set_selected_index(int64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_selected_index");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_selected_index(value);
        }

        easyvrui::tabpage *get_selected_page() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_page");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto result = this->template convert_override_value<easyvrui::tabpage *>(python_override_result);
                this->retain_override_result(static_cast<const base_type &>(*this), "get_selected_page_const", python_override_result);
                return result;
            }

            return base_type::get_selected_page();
        }

        easyvrui::tab_position_t get_tab_position() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tab_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::tab_position_t>(python_override_callback());
            }

            return base_type::get_tab_position();
        }

        void set_tab_position(easyvrui::tab_position_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_tab_position");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_tab_position(value);
        }

        uint64_t get_tab_size() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tab_size");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_tab_size();
        }

        void set_tab_size(uint64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_tab_size");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_tab_size(value);
        }

        bool get_page_close_button_visible() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_page_close_button_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_page_close_button_visible();
        }

        void set_page_close_button_visible(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_page_close_button_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_page_close_button_visible(value);
        }

        const easyvrui::font_t &get_tab_font() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tab_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_tab_font_override_value = this->template convert_override_value<easyvrui::font_t>(python_override_result);
                return get_tab_font_override_value;
            }

            return base_type::get_tab_font();
        }

        void set_tab_font(const easyvrui::font_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_tab_font");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_tab_font(value);
        }

        uint32_t get_tab_foreground_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tab_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_tab_foreground_color();
        }

        void set_tab_foreground_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_tab_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_tab_foreground_color(value);
        }

        uint32_t get_tab_background_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_tab_background_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_tab_background_color();
        }

        void set_tab_background_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_tab_background_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_tab_background_color(value);
        }

        uint32_t get_selected_tab_foreground_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_tab_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_selected_tab_foreground_color();
        }

        void set_selected_tab_foreground_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_selected_tab_foreground_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_selected_tab_foreground_color(value);
        }

        uint32_t get_selected_tab_background_color() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_tab_background_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint32_t>(python_override_callback());
            }

            return base_type::get_selected_tab_background_color();
        }

        void set_selected_tab_background_color(uint32_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_selected_tab_background_color");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_selected_tab_background_color(value);
        }

        easyvrui::tabpage_collection &call_base_get_control_list()
        {
            return base_type::get_control_list();
        }

        const easyvrui::tabpage_collection &call_base_get_control_list() const
        {
            return base_type::get_control_list();
        }

        void call_base_validate_control(const easyvrui::control &item) const
        {
            base_type::validate_control(item);
        }

        std::vector<easyvrui::control *> call_base_get_active_control_list() const
        {
            return base_type::get_active_control_list();
        }

        bool call_base_is_control_active(const easyvrui::control &item) const
        {
            return base_type::is_control_active(item);
        }

        void call_base_notify_selected_index(int64_t previous)
        {
            base_type::notify_selected_index(previous);
        }

        void call_base_refresh_layout()
        {
            base_type::refresh_layout();
        }

        std::size_t call_base_get_focus_target_count() const
        {
            return base_type::get_focus_target_count();
        }

        std::size_t call_base_get_focus_target_at(double left, double top) const
        {
            return base_type::get_focus_target_at(left, top);
        }

        std::optional<easyvrui::rectangle_t> call_base_get_managed_control_rectangle(const easyvrui::control &item, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_managed_control_rectangle(item, rectangle);
        }

        std::optional<int64_t> call_base_get_selection_index_at(double left, double top, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_selection_index_at(left, top, rectangle);
        }

        void call_base_process_input(easyvrui::event_data_t &event)
        {
            base_type::process_input(event);
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};