#pragma once

#include "python_selection_trampoline.h"
#include "easyvrui/control/treeview.h"

template <typename base_type = easyvrui::treeview>
class python_treeview_trampoline : public python_selection_trampoline<base_type>
{
    public:
        using python_selection_trampoline<base_type>::python_selection_trampoline;
};