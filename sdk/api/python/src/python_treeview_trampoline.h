#pragma once

#include "python_selection_trampoline.h"
#include "easyvrui/control/treeview.h"
#include <pybind11/stl.h>
#include <cstdint>
#include <string>
#include <vector>

template <typename base_type>
class python_treeview_trampoline : public python_selection_trampoline<base_type>
{
    private:
        mutable std::vector<easyvrui::tree_node_t> node_list_cache;
        mutable std::u32string selected_node_cache;

    protected:
        uint64_t get_scroll_offset() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_scroll_offset);
        }

        void set_scroll_offset(uint64_t value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_scroll_offset, value);
        }

        uint64_t get_maximum_scroll_offset() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_maximum_scroll_offset);
        }

    public:
        explicit python_treeview_trampoline(const std::u32string &name) : python_selection_trampoline<base_type>(name)
        {
        }

        const std::vector<easyvrui::tree_node_t> &get_node_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_node_list");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                node_list_cache = callback().template cast<std::vector<easyvrui::tree_node_t>>();
                return node_list_cache;
            }

            return base_type::get_node_list();
        }

        void set_node_list(std::vector<easyvrui::tree_node_t> value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_node_list, value);
        }

        const std::u32string &get_selected_node() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_selected_node");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                selected_node_cache = callback().template cast<std::u32string>();
                return selected_node_cache;
            }

            return base_type::get_selected_node();
        }

        void set_selected_node(const std::u32string &value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_selected_node, value);
        }

        uint64_t get_row_height() const override
        {
            using return_type = uint64_t;
            PYBIND11_OVERRIDE(return_type, base_type, get_row_height);
        }

        bool get_vertical_scrollbar_visible() const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_vertical_scrollbar_visible);
        }

        bool begin_scrollbar_drag(double local_x, double local_y) override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, begin_scrollbar_drag, local_x, local_y);
        }

        void update_scrollbar_drag(double local_x, double local_y) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, update_scrollbar_drag, local_x, local_y);
        }

        void end_scrollbar_drag() override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, end_scrollbar_drag);
        }

        bool get_node_expanded(const std::u32string &name) const override
        {
            using return_type = bool;
            PYBIND11_OVERRIDE(return_type, base_type, get_node_expanded, name);
        }

        void set_node_expanded(const std::u32string &name, bool value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_node_expanded, name, value);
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
};