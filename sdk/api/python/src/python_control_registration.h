#pragma once

#include <pybind11/pybind11.h>

class python_control_registration
{
    private:
        static void bind_control_base(pybind11::module_ &module);
        static void bind_control(pybind11::module_ &module);
        static void bind_text_control(pybind11::module_ &module);
        static void bind_selection_control(pybind11::module_ &module);
        static void bind_item_control(pybind11::module_ &module);
        static void bind_container_control(pybind11::module_ &module);
        static void bind_panel(pybind11::module_ &module);
        static void bind_file_address_bar(pybind11::module_ &module);
        static void bind_tabpage(pybind11::module_ &module);
        static void bind_label(pybind11::module_ &module);
        static void bind_rich_label(pybind11::module_ &module);
        static void bind_button(pybind11::module_ &module);
        static void bind_textbox(pybind11::module_ &module);
        static void bind_combobox(pybind11::module_ &module);
        static void bind_datetime_selector(pybind11::module_ &module);
        static void bind_listbox(pybind11::module_ &module);
        static void bind_tabcontrol(pybind11::module_ &module);
        static void bind_window(pybind11::module_ &module);
        static void bind_checkbox(pybind11::module_ &module);
        static void bind_radiobutton(pybind11::module_ &module);
        static void bind_numericupdown(pybind11::module_ &module);
        static void bind_slider(pybind11::module_ &module);
        static void bind_progressbar(pybind11::module_ &module);
        static void bind_treeview(pybind11::module_ &module);
        static void bind_scrollpanel(pybind11::module_ &module);
        static void bind_image(pybind11::module_ &module);
        static void bind_splitter(pybind11::module_ &module);
        static void bind_screen(pybind11::module_ &module);

    public:
        static void bind_type_list(pybind11::module_ &module);
};