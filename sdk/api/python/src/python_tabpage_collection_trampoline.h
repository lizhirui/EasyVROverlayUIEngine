#pragma once

#include "python_control_collection_trampoline.h"
#include "easyvrui/control/tabpage.h"
#include "easyvrui/control/tabpage_collection.h"
#include <pybind11/pybind11.h>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>

template <typename base_type = easyvrui::tabpage_collection>
class python_tabpage_collection_trampoline : public python_control_collection_trampoline<base_type>
{
    public:
        using python_control_collection_trampoline<base_type>::python_control_collection_trampoline;
};