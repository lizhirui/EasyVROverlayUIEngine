#pragma once

#include "easyvrui/control/window.h"
#include "python_control_hook.h"
#include "python_event_binding.h"
#include "python_override_support.h"
#include "python_render_context.h"
#include "easyvrui/control/blank.h"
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

namespace easyvrui
{
    class text_control;
    class selection_control;
    class item_control;
}

class python_blank_trampoline : public easyvrui::blank, public python_control_hook, public pybind11::trampoline_self_life_support, protected python_override_support
{
    private:
        using base_type = easyvrui::blank;
        mutable std::u32string get_name_override_value{};
        mutable std::u32string get_type_override_value{};
        mutable easyvrui::rectangle_t get_rect_override_value{};

        void render_base(easyvrui::render_context &context) const override
        {
            base_type::render(context);
        }

        void render_overlay_base(easyvrui::render_context &context) const override
        {
            base_type::render_overlay(context);
        }

    protected:
        template <typename... argument_type_list>
        bool invoke_render(const char *name, easyvrui::render_context &context, argument_type_list &&...argument_list) const
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), name);
            const auto &callback = python_override_guard.get_callback();

            if(!callback)
            {
                return false;
            }

            auto view = std::make_shared<python_render_context>(context, *this);

            try
            {
                callback(view, std::forward<argument_type_list>(argument_list)...);
                view->close_context();
            }
            catch(...)
            {
                view->close_context();
                throw;
            }

            return true;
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

        std::size_t get_focus_target_index() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_focus_target_index");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::size_t>(python_override_callback());
            }

            return base_type::get_focus_target_index();
        }

        void set_focus_target_index(std::size_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_focus_target_index");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_focus_target_index(value);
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

        easyvrui::rectangle_t get_input_rectangle() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_input_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::rectangle_t>(python_override_callback());
            }

            return base_type::get_input_rectangle();
        }

        double get_content_top() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_content_top");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<double>(python_override_callback());
            }

            return base_type::get_content_top();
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
        explicit python_blank_trampoline(const std::u32string &name);

        uint64_t get_id() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_id");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_id();
        }

        easyvrui::control_base *get_parent() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_parent");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::control_base *>(python_override_callback());
            }

            return base_type::get_parent();
        }

        bool get_disposed() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_disposed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_disposed();
        }

        void invalidate() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "invalidate");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::invalidate();
        }

        void dispose() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "dispose");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::dispose();
        }

        void begin_invoke(std::function<void()> callback) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "begin_invoke");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(callback));
                return;
            }

            base_type::begin_invoke(callback);
        }

        const std::u32string &get_name() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_name");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_name_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_name_override_value;
            }

            return base_type::get_name();
        }

        const std::u32string &get_type() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_type");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_type_override_value = this->template convert_override_value<std::u32string>(python_override_result);
                return get_type_override_value;
            }

            return base_type::get_type();
        }

        const easyvrui::rectangle_t &get_rect() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_rect");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                auto rectangle = python_override_result.template cast<python_rect>();
                get_rect_override_value = rectangle.refers_to(*this) ? base_type::get_rect() : rectangle.get_value();
                return get_rect_override_value;
            }

            return base_type::get_rect();
        }

        void set_rect(const easyvrui::rectangle_t &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_rect");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_rect(value);
        }

        easyvrui::rectangle_t get_absolute_rectangle() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_absolute_rectangle");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<easyvrui::rectangle_t>(python_override_callback());
            }

            return base_type::get_absolute_rectangle();
        }

        bool get_focused() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_focused");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback());
            }

            return base_type::get_focused();
        }

        std::shared_ptr<easyvrui::window> get_owning_window() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_owning_window");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::shared_ptr<easyvrui::window>>(python_override_callback());
            }

            return base_type::get_owning_window();
        }

        void cancel_pointer_capture(const std::u32string &hand) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "cancel_pointer_capture");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(hand));
                return;
            }

            base_type::cancel_pointer_capture(hand);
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

        void call_base_process_input(easyvrui::event_data_t &event)
        {
            base_type::process_input(event);
        }

        std::size_t call_base_get_focus_target_count() const
        {
            return base_type::get_focus_target_count();
        }

        std::size_t call_base_get_focus_target_index() const
        {
            return base_type::get_focus_target_index();
        }

        void call_base_set_focus_target_index(std::size_t value)
        {
            base_type::set_focus_target_index(value);
        }

        void call_base_refresh_layout()
        {
            base_type::refresh_layout();
        }

        easyvrui::rectangle_t call_base_get_input_rectangle() const
        {
            return base_type::get_input_rectangle();
        }

        double call_base_get_content_top() const
        {
            return base_type::get_content_top();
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