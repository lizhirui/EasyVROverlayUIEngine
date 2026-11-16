#pragma once

#include "easyvrui/control/control.h"
#include "easyvrui/render/render_context.h"
#include <pybind11/pybind11.h>

class python_render_context
{
    private:
        class inset_rectangle_descriptor;
        friend class python_control_binding;

        template <typename base_type>
        friend class python_grid_trampoline;
        easyvrui::render_context *context;
        const easyvrui::control *owner;

        easyvrui::render_context &get_context() const;
        easyvrui::render_context &get_native_context(const easyvrui::control &expected_owner) const;
        static easyvrui::render_rectangle_t get_rectangle_value(pybind11::handle value);

    public:
        python_render_context(easyvrui::render_context &context, const easyvrui::control &owner);
        void close_context();
        static void bind_type(pybind11::module_ &module);
};