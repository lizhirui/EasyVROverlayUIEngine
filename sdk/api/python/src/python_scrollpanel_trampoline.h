#pragma once

#include "python_container_trampoline.h"
#include "easyvrui/control/scrollpanel.h"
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

template <typename base_type = easyvrui::scrollpanel>
class python_scrollpanel_trampoline : public python_container_trampoline<base_type>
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

        uint64_t get_horizontal_scroll_offset() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_horizontal_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_horizontal_scroll_offset();
        }

        void set_horizontal_scroll_offset(uint64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_horizontal_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_horizontal_scroll_offset(value);
        }

        uint64_t get_vertical_scroll_offset() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_vertical_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_vertical_scroll_offset();
        }

        void set_vertical_scroll_offset(uint64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_vertical_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_vertical_scroll_offset(value);
        }

        uint64_t get_maximum_vertical_scroll_offset() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_maximum_vertical_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_maximum_vertical_scroll_offset();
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

        void render_overlay(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render_overlay", context))
            {
                base_type::render_overlay(context);
            }
        }

    public:
        using python_container_trampoline<base_type>::python_container_trampoline;

        bool get_horizontal_scrollbar_visible() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_horizontal_scrollbar_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_horizontal_scrollbar_visible();
        }

        void set_horizontal_scrollbar_visible(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_horizontal_scrollbar_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_horizontal_scrollbar_visible(value);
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

        void set_vertical_scrollbar_visible(bool value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_vertical_scrollbar_visible");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_vertical_scrollbar_visible(value);
        }

        easyvrui::render_rectangle_t get_viewport_rectangle(const easyvrui::render_rectangle_t &rectangle) const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_viewport_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::render_rectangle_t>(python_override_callback(this->convert_override_argument(rectangle)));
            }

            return base_type::get_viewport_rectangle(rectangle);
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

        easyvrui::view_state capture_view_state() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "capture_view_state");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::view_state>(python_override_callback());
            }

            return base_type::capture_view_state();
        }

        void restore_view_state(const easyvrui::view_state &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "restore_view_state");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::restore_view_state(value);
        }

        void call_base_refresh_layout()
        {
            base_type::refresh_layout();
        }

        void call_base_notify_control_added(easyvrui::control &child, std::size_t index)
        {
            base_type::notify_control_added(child, index);
        }

        void call_base_notify_control_removed(easyvrui::control &child, std::size_t index)
        {
            base_type::notify_control_removed(child, index);
        }

        uint64_t call_base_get_horizontal_scroll_offset() const
        {
            return base_type::get_horizontal_scroll_offset();
        }

        void call_base_set_horizontal_scroll_offset(uint64_t value)
        {
            base_type::set_horizontal_scroll_offset(value);
        }

        uint64_t call_base_get_vertical_scroll_offset() const
        {
            return base_type::get_vertical_scroll_offset();
        }

        void call_base_set_vertical_scroll_offset(uint64_t value)
        {
            base_type::set_vertical_scroll_offset(value);
        }

        uint64_t call_base_get_maximum_vertical_scroll_offset() const
        {
            return base_type::get_maximum_vertical_scroll_offset();
        }

        std::optional<easyvrui::rectangle_t> call_base_get_managed_control_rectangle(const easyvrui::control &child, const easyvrui::rectangle_t &rectangle) const
        {
            return base_type::get_managed_control_rectangle(child, rectangle);
        }

        void call_base_process_input(easyvrui::event_data_t &event)
        {
            base_type::process_input(event);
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