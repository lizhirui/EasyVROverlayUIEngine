#include "blank.h"
#include "control.h"
#include "control_base.h"
#include "render/render_context.h"
#include <string>

namespace easyvrui
{
    bool blank::get_visible() const
    {
        return false;
    }

    void blank::set_visible(bool)
    {
    }

    bool blank::get_enabled() const
    {
        return false;
    }

    void blank::set_enabled(bool)
    {
    }

    bool blank::is_focusable() const
    {
        return false;
    }

    void blank::process_input(control_input_event_args_t &)
    {
    }

    void blank::render(render_context &) const
    {
    }

    void blank::render_overlay(render_context &) const
    {
    }

    blank::blank(const u32string &name) : control(name, CONTROL_TYPE)
    {
        visible = false;
        enabled = false;
    }

    blank::~blank() = default;
}