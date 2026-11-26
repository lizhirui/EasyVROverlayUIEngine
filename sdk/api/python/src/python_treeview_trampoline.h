#pragma once

#include "python_selection_trampoline.h"
#include "easyvrui/control/treeview.h"

template <typename base_type = easyvrui::treeview>
class python_treeview_trampoline : public python_selection_trampoline<base_type>
{
    public:
        using python_selection_trampoline<base_type>::python_selection_trampoline;

        uint64_t get_row_height() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_row_height);
        }

        bool get_vertical_scrollbar_visible() const override
        {
            PYBIND11_OVERRIDE(bool, base_type, get_vertical_scrollbar_visible);
        }
};