#pragma once

#include "python_selection_trampoline.h"
#include "easyvrui/control/listview.h"

template <typename base_type = easyvrui::listview>
class python_listview_trampoline : public python_selection_trampoline<base_type>
{
    public:
        using python_selection_trampoline<base_type>::python_selection_trampoline;

        std::optional<size_t> call_base_get_item_index_at(double left, double top) const
        {
            return base_type::get_item_index_at(left, top);
        }

        uint64_t get_row_height() const override
        {
            PYBIND11_OVERRIDE(uint64_t, base_type, get_row_height);
        }

        void set_row_height(uint64_t value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_row_height, value);
        }
};