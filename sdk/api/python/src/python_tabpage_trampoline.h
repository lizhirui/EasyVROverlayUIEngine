#pragma once

#include "python_panel_trampoline.h"
#include "easyvrui/control/tabpage.h"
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

template <typename base_type = easyvrui::tabpage>
class python_tabpage_trampoline : public python_panel_trampoline<base_type>
{
    protected:
        void render(easyvrui::render_context &context) const override
        {
            if(!this->invoke_render("render", context))
            {
                base_type::render(context);
            }
        }

    public:
        using python_panel_trampoline<base_type>::python_panel_trampoline;

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};