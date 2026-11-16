#pragma once

#include "python_grid_trampoline.h"
#include "easyvrui/control/listview.h"
#include <pybind11/stl.h>
#include <string>
#include <vector>

template <typename base_type>
class python_listview_trampoline : public python_grid_trampoline<base_type>
{
    private:
        mutable std::vector<easyvrui::listview_column_t> listview_column_list_cache;
        mutable std::vector<easyvrui::listview_row_t> row_list_cache;

    public:
        explicit python_listview_trampoline(const std::u32string &name) : python_grid_trampoline<base_type>(name)
        {
        }

        const std::vector<easyvrui::listview_column_t> &get_listview_column_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_listview_column_list");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                listview_column_list_cache = callback().template cast<std::vector<easyvrui::listview_column_t>>();
                return listview_column_list_cache;
            }

            return base_type::get_listview_column_list();
        }

        void set_column_list(std::vector<easyvrui::listview_column_t> value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_column_list, value);
        }

        const std::vector<easyvrui::listview_row_t> &get_row_list() const override
        {
            auto python_override_guard = this->get_override_scope(static_cast<const base_type *>(this), "get_row_list");
            const auto &callback = python_override_guard.get_callback();

            if(callback)
            {
                row_list_cache = callback().template cast<std::vector<easyvrui::listview_row_t>>();
                return row_list_cache;
            }

            return base_type::get_row_list();
        }

        void set_row_list(std::vector<easyvrui::listview_row_t> value) override
        {
            using return_type = void;
            PYBIND11_OVERRIDE(return_type, base_type, set_row_list, value);
        }
};