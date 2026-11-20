#pragma once

#include "control.h"
#include "engine_interface_api.h"
#include <string>

namespace easyvrui
{
    class blank : public control
    {
        private:
            using control::get_tooltip_text;
            using control::on_tooltip_text_changed;
            using control::set_tooltip_text;
            static constexpr char32_t CONTROL_TYPE[] = U"blank";
            using control::activate;
            using control::focus;
            using control::get_background_color;
            using control::get_tab_index;
            using control::hide;
            using control::on_background_color_changed;
            using control::on_click;
            using control::on_controller_input;
            using control::on_enabled_changed;
            using control::on_focus_in;
            using control::on_focus_out;
            using control::on_key_down;
            using control::on_key_up;
            using control::on_pointer_down;
            using control::on_pointer_enter;
            using control::on_pointer_leave;
            using control::on_pointer_move;
            using control::on_pointer_up;
            using control::on_scroll;
            using control::on_tab_index_changed;
            using control::on_visible_changed;
            using control::set_background_color;
            using control::set_tab_index;
            using control::show;

            ENGINE_INTERFACE_API bool get_visible() const override;
            ENGINE_INTERFACE_API void set_visible(bool value) override;
            ENGINE_INTERFACE_API bool get_enabled() const override;
            ENGINE_INTERFACE_API void set_enabled(bool value) override;
            ENGINE_INTERFACE_API bool is_focusable() const override;

        protected:
            ENGINE_INTERFACE_API void process_input(control_input_event_args_t &event) override;
            ENGINE_INTERFACE_API void render(render_context &context) const override;
            ENGINE_INTERFACE_API void render_overlay(render_context &context) const override;

        public:
            ENGINE_INTERFACE_API explicit blank(const u32string &name);
            ENGINE_INTERFACE_API ~blank() override;
    };
}