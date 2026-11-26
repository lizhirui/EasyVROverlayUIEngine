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
    private:
        mutable std::u32string text_cache;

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

        const std::u32string &get_text() const override
        {
            auto scope = this->get_override_scope(static_cast<const base_type *>(this), "get_text");
            const auto &callback = scope.get_callback();

            if(callback)
            {
                text_cache = this->template convert_override_value<std::u32string>(callback());
                return text_cache;
            }

            return base_type::get_text();
        }

        void set_text(const std::u32string &value) override
        {
            PYBIND11_OVERRIDE(void, base_type, set_text, value);
        }

        void call_base_render(easyvrui::render_context &context) const
        {
            base_type::render(context);
        }
};