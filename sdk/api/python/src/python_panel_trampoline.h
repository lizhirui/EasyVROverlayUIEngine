#pragma once

#include "python_container_trampoline.h"
#include "easyvrui/control/panel.h"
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

template <typename base_type = easyvrui::panel>
class python_panel_trampoline : public python_container_trampoline<base_type>
{
    public:
        using python_container_trampoline<base_type>::python_container_trampoline;
};