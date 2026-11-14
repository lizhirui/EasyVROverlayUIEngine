#pragma once

#include "easyvr/control/control.h"
#include "easyvr/render/render_context.h"
#include <pybind11/pybind11.h>

class python_render_context
{
    private:
        friend class python_control_binding;
        easyvr::render_context *context;
        const easyvr::control *owner;

        easyvr::render_context &get_context() const;
        easyvr::render_context &get_native_context(const easyvr::control &expected_owner) const;
        static easyvr::render_rectangle_t get_rectangle_value(pybind11::handle value);

    public:
        python_render_context(easyvr::render_context &context, const easyvr::control &owner);
        void close_context();
        static void bind_type(pybind11::module_ &module);
};