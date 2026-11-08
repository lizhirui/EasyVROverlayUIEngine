#pragma once

#include <pybind11/pybind11.h>

class python_control_registration
{
    private:
        static void bind_control_base(pybind11::module_ &module);
        static void bind_control(pybind11::module_ &module);
        static void bind_text_control(pybind11::module_ &module);
        static void bind_item_control(pybind11::module_ &module);
        static void bind_container_control(pybind11::module_ &module);
        static void bind_panel(pybind11::module_ &module);
        static void bind_tabpage(pybind11::module_ &module);
        static void bind_label(pybind11::module_ &module);
        static void bind_button(pybind11::module_ &module);
        static void bind_textbox(pybind11::module_ &module);
        static void bind_combobox(pybind11::module_ &module);
        static void bind_listbox(pybind11::module_ &module);
        static void bind_tabcontrol(pybind11::module_ &module);
        static void bind_window(pybind11::module_ &module);

    public:
        static void bind_type_list(pybind11::module_ &module);
};