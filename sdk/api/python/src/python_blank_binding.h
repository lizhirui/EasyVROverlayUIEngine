#pragma once

#include <pybind11/pybind11.h>
#include <array>
#include <string_view>

class python_blank_binding
{
    private:
        static constexpr auto HIDDEN_NAME_LIST = std::to_array<std::string_view>({"visible", "enabled", "background_color", "tooltip_text", "on_tooltip_text_changed", "tab_index", "get_visible", "set_visible", "get_enabled", "set_enabled", "get_background_color", "set_background_color", "get_tab_index", "set_tab_index", "show", "hide", "focus", "activate", "focusable", "render", "render_overlay", "process_input", "get_input_rectangle", "get_content_top", "on_background_color_changed", "on_visible_changed", "on_enabled_changed", "on_tab_index_changed", "on_pointer_enter", "on_pointer_leave", "on_pointer_move", "on_pointer_down", "on_pointer_up", "on_click", "on_scroll", "on_focus_in", "on_focus_out", "on_key_down", "on_key_up", "on_controller_input"});

        static bool is_hidden_name(std::string_view name);
        static pybind11::object get_attribute(pybind11::handle self, const pybind11::str &name);
        static void set_attribute(pybind11::handle self, const pybind11::str &name, pybind11::handle value);

    public:
        static void bind_type(pybind11::module_ &module);
};