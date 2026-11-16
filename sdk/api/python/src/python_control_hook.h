#pragma once

namespace easyvrui
{
    class render_context;
}

class python_control_binding;

class python_control_hook
{
    private:
        friend class python_control_binding;
        virtual void render_base(easyvrui::render_context &context) const = 0;
        virtual void render_overlay_base(easyvrui::render_context &context) const = 0;

    public:
        virtual ~python_control_hook() = default;
};