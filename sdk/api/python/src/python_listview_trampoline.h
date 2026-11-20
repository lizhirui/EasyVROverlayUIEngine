#pragma once

#include "python_selection_trampoline.h"
#include "easyvrui/control/listview.h"

template <typename base_type = easyvrui::listview>
class python_listview_trampoline : public python_selection_trampoline<base_type>
{
    public:
        using python_selection_trampoline<base_type>::python_selection_trampoline;
};