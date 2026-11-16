#pragma once

#include "python_selection_trampoline.h"
#include "easyvrui/control/item_control.h"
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

template <typename base_type = easyvrui::item_control>
class python_item_control_trampoline : public python_selection_trampoline<base_type>
{
    private:
        mutable std::vector<std::u32string> get_item_list_override_value{};

    protected:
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

        bool begin_scrollbar_drag(double left, double top) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "begin_scrollbar_drag");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<bool>(python_override_callback(this->convert_override_argument(left), this->convert_override_argument(top)));
            }

            return base_type::begin_scrollbar_drag(left, top);
        }

        void update_scrollbar_drag(double left, double top) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "update_scrollbar_drag");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(left), this->convert_override_argument(top));
                return;
            }

            base_type::update_scrollbar_drag(left, top);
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

        void refresh_item_list() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "refresh_item_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::refresh_item_list();
        }

        void notify_selection_changed(int64_t previous_index, const std::u32string &previous_item, int64_t next_index, const std::u32string &next_item) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_selection_changed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(previous_index), this->convert_override_argument(previous_item), this->convert_override_argument(next_index), this->convert_override_argument(next_item));
                return;
            }

            base_type::notify_selection_changed(previous_index, previous_item, next_index, next_item);
        }

        void notify_item_list_changed(const std::vector<std::u32string> &previous, int64_t previous_index, const std::u32string &previous_item, uint64_t previous_scroll) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "notify_item_list_changed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(previous), this->convert_override_argument(previous_index), this->convert_override_argument(previous_item), this->convert_override_argument(previous_scroll));
                return;
            }

            base_type::notify_item_list_changed(previous, previous_index, previous_item, previous_scroll);
        }

        uint64_t get_scroll_offset() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_scroll_offset();
        }

        void set_scroll_offset(uint64_t value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_scroll_offset");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_scroll_offset(value);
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

        void handle_item_list_changed(const std::vector<std::u32string> &previous) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "handle_item_list_changed");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(previous));
                return;
            }

            base_type::handle_item_list_changed(previous);
        }

        void render_item_list(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle) const override
        {
            if(!this->invoke_render("render_item_list", context, this->convert_override_argument(rectangle)))
            {
                base_type::render_item_list(context, rectangle);
            }
        }

    public:
        using python_selection_trampoline<base_type>::python_selection_trampoline;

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

        const std::vector<std::u32string> &get_item_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_item_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                auto python_override_result = python_override_callback();
                get_item_list_override_value = this->template convert_override_value<std::vector<std::u32string>>(python_override_result);
                return get_item_list_override_value;
            }

            return base_type::get_item_list();
        }

        void set_item_list(const std::vector<std::u32string> &value) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "set_item_list");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(value));
                return;
            }

            base_type::set_item_list(value);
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

        void clear_selection() override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "clear_selection");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback();
                return;
            }

            base_type::clear_selection();
        }

        std::u32string get_selected_item() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_item");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<std::u32string>(python_override_callback());
            }

            return base_type::get_selected_item();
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

        void scroll_into_view(uint64_t index) override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "scroll_into_view");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                python_override_callback(this->convert_override_argument(index));
                return;
            }

            base_type::scroll_into_view(index);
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

        uint64_t get_first_visible_index() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_first_visible_index");
            const auto &python_override_callback = python_override_guard.get_callback();

            if(python_override_callback)
            {
                return this->template convert_override_value<uint64_t>(python_override_callback());
            }

            return base_type::get_first_visible_index();
        }

        bool call_base_get_vertical_scrollbar_visible() const
        {
            return base_type::get_vertical_scrollbar_visible();
        }

        bool call_base_begin_scrollbar_drag(double left, double top)
        {
            return base_type::begin_scrollbar_drag(left, top);
        }

        void call_base_update_scrollbar_drag(double left, double top)
        {
            base_type::update_scrollbar_drag(left, top);
        }

        void call_base_end_scrollbar_drag()
        {
            base_type::end_scrollbar_drag();
        }

        void call_base_refresh_layout()
        {
            base_type::refresh_layout();
        }

        void call_base_refresh_item_list()
        {
            base_type::refresh_item_list();
        }

        void call_base_notify_selection_changed(int64_t previous_index, const std::u32string &previous_item, int64_t next_index, const std::u32string &next_item)
        {
            base_type::notify_selection_changed(previous_index, previous_item, next_index, next_item);
        }

        void call_base_notify_item_list_changed(const std::vector<std::u32string> &previous, int64_t previous_index, const std::u32string &previous_item, uint64_t previous_scroll)
        {
            base_type::notify_item_list_changed(previous, previous_index, previous_item, previous_scroll);
        }

        uint64_t call_base_get_scroll_offset() const
        {
            return base_type::get_scroll_offset();
        }

        void call_base_set_scroll_offset(uint64_t value)
        {
            base_type::set_scroll_offset(value);
        }

        uint64_t call_base_get_maximum_scroll_offset() const
        {
            return base_type::get_maximum_scroll_offset();
        }

        void call_base_handle_item_list_changed(const std::vector<std::u32string> &previous)
        {
            base_type::handle_item_list_changed(previous);
        }

        void call_base_render_item_list(easyvrui::render_context &context, const easyvrui::render_rectangle_t &rectangle) const
        {
            base_type::render_item_list(context, rectangle);
        }
};