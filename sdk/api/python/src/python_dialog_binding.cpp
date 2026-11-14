#include "python_dialog_binding.h"
#include "easyvr/dialog/dialog_window.h"
#include "easyvr/dialog/color_dialog.h"
#include "easyvr/dialog/file_dialog.h"
#include "easyvr/dialog/file_open_dialog.h"
#include "easyvr/dialog/file_save_dialog.h"
#include "easyvr/dialog/font_dialog.h"
#include "easyvr/dialog/inputbox.h"
#include "easyvr/dialog/messagebox.h"
#include <pybind11/stl.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace std;

void python_dialog_binding::bind_type_list(pybind11::module_ &module)
{
    pybind11::enum_<easyvr::messagebox_icon_t>(module, "messagebox_icon")
    .value("none", easyvr::messagebox_icon_t::none)
    .value("information", easyvr::messagebox_icon_t::information)
    .value("warning", easyvr::messagebox_icon_t::warning)
    .value("error", easyvr::messagebox_icon_t::error)
    .value("question", easyvr::messagebox_icon_t::question);
    pybind11::enum_<easyvr::messagebox_button_set_t>(module, "messagebox_button_set")
    .value("ok", easyvr::messagebox_button_set_t::ok)
    .value("ok_cancel", easyvr::messagebox_button_set_t::ok_cancel)
    .value("yes_no", easyvr::messagebox_button_set_t::yes_no)
    .value("yes_no_cancel", easyvr::messagebox_button_set_t::yes_no_cancel)
    .value("retry_cancel", easyvr::messagebox_button_set_t::retry_cancel)
    .value("abort_retry_ignore", easyvr::messagebox_button_set_t::abort_retry_ignore);
    pybind11::enum_<easyvr::messagebox_result_t>(module, "messagebox_result")
    .value("none", easyvr::messagebox_result_t::none)
    .value("ok", easyvr::messagebox_result_t::ok)
    .value("cancel", easyvr::messagebox_result_t::cancel)
    .value("yes", easyvr::messagebox_result_t::yes)
    .value("no", easyvr::messagebox_result_t::no)
    .value("retry", easyvr::messagebox_result_t::retry)
    .value("abort", easyvr::messagebox_result_t::abort)
    .value("ignore", easyvr::messagebox_result_t::ignore);
    pybind11::class_<easyvr::file_filter_t>(module, "file_filter")
    .def(pybind11::init<>())

    .def(pybind11::init([](const u32string &name, const vector<u32string> &pattern_list)
    {
        return easyvr::file_filter_t{name, pattern_list};
    }),
    pybind11::arg("name"), pybind11::arg("pattern_list"))
    .def_readwrite("name", &easyvr::file_filter_t::name)
    .def_readwrite("pattern_list", &easyvr::file_filter_t::pattern_list);
    pybind11::class_<easyvr::messagebox_button_t>(module, "messagebox_button")

    .def(pybind11::init([](const u32string &result, const u32string &text)
    {
        return easyvr::messagebox_button_t{result, text};
    }),
    pybind11::arg("result"), pybind11::arg("text"))
    .def_readwrite("result", &easyvr::messagebox_button_t::result)
    .def_readwrite("text", &easyvr::messagebox_button_t::text);
    pybind11::class_<easyvr::dialog_window, easyvr::window, pybind11::smart_holder>(module, "dialog_window", pybind11::dynamic_attr())
    .def("show_dialog", &easyvr::dialog_window::show_dialog, pybind11::arg("owner"), pybind11::keep_alive<0, 1>(), pybind11::keep_alive<0, 2>());
    pybind11::class_<easyvr::messagebox, easyvr::dialog_window, pybind11::smart_holder>(module, "messagebox", pybind11::dynamic_attr())
    .def(pybind11::init<const u32string &>(), pybind11::arg("name"))
    .def_property("message", &easyvr::messagebox::get_message, &easyvr::messagebox::set_message)
    .def_property("icon", &easyvr::messagebox::get_message_icon, &easyvr::messagebox::set_icon)
    .def_property_readonly("result_enum", &easyvr::messagebox::get_result_enum)
    .def_property_readonly("result_future", &easyvr::messagebox::get_result_future)
    .def("show_dialog", &easyvr::messagebox::show_dialog, pybind11::arg("owner"), pybind11::keep_alive<0, 1>(), pybind11::keep_alive<0, 2>())
    .def("set_button_set", &easyvr::messagebox::set_button_set, pybind11::arg("button_set"))
    .def_property("button_list", &easyvr::messagebox::get_button_list, &easyvr::messagebox::set_button_list);
    pybind11::class_<easyvr::inputbox, easyvr::dialog_window, pybind11::smart_holder>(module, "inputbox", pybind11::dynamic_attr())
    .def(pybind11::init<const u32string &>(), pybind11::arg("name"))
    .def_property("prompt", &easyvr::inputbox::get_prompt, &easyvr::inputbox::set_prompt)
    .def_property("text", &easyvr::inputbox::get_text, &easyvr::inputbox::set_text)
    .def_property("max_length", &easyvr::inputbox::get_max_length, &easyvr::inputbox::set_max_length)
    .def_property_readonly("accepted", &easyvr::inputbox::get_accepted);
    pybind11::class_<easyvr::file_dialog, easyvr::dialog_window, pybind11::smart_holder>(module, "file_dialog", pybind11::dynamic_attr())
    .def_property_readonly("directory", &easyvr::file_dialog::get_directory)
    .def("set_directory", &easyvr::file_dialog::set_directory, pybind11::arg("directory"))
    .def_property("filename", &easyvr::file_dialog::get_filename, &easyvr::file_dialog::set_filename)
    .def_property_readonly("selected_path", &easyvr::file_dialog::get_selected_path)
    .def_property_readonly("loading", &easyvr::file_dialog::get_loading)
    .def_property_readonly("status_text", &easyvr::file_dialog::get_status_text)
    .def_property("filter_list", &easyvr::file_dialog::get_filter_list, &easyvr::file_dialog::set_filter_list)
    .def_property("filter_index", &easyvr::file_dialog::get_filter_index, &easyvr::file_dialog::set_filter_index);
    pybind11::class_<easyvr::file_open_dialog, easyvr::file_dialog, pybind11::smart_holder>(module, "file_open_dialog", pybind11::dynamic_attr())
    .def(pybind11::init<const u32string &>(), pybind11::arg("name"));
    pybind11::class_<easyvr::file_save_dialog, easyvr::file_dialog, pybind11::smart_holder>(module, "file_save_dialog", pybind11::dynamic_attr())
    .def(pybind11::init<const u32string &>(), pybind11::arg("name"))
    .def_property("confirm_overwrite", &easyvr::file_save_dialog::get_confirm_overwrite, &easyvr::file_save_dialog::set_confirm_overwrite)
    .def_property("default_extension", &easyvr::file_save_dialog::get_default_extension, &easyvr::file_save_dialog::set_default_extension);
    pybind11::class_<easyvr::font_dialog, easyvr::dialog_window, pybind11::smart_holder>(module, "font_dialog", pybind11::dynamic_attr())
    .def(pybind11::init<const u32string &>(), pybind11::arg("name"))
    .def_property("font", &easyvr::font_dialog::get_font, &easyvr::font_dialog::set_font, pybind11::return_value_policy::copy)
    .def_property("default_font", &easyvr::font_dialog::get_default_font, &easyvr::font_dialog::set_default_font, pybind11::return_value_policy::copy)
    .def_property_readonly("accepted", &easyvr::font_dialog::get_accepted)
    .def_property_readonly("font_family_list", &easyvr::font_dialog::get_font_family_list)
    .def("get_font", &easyvr::font_dialog::get_font, pybind11::return_value_policy::copy)
    .def("set_font", &easyvr::font_dialog::set_font)
    .def("get_default_font", &easyvr::font_dialog::get_default_font, pybind11::return_value_policy::copy)
    .def("set_default_font", &easyvr::font_dialog::set_default_font)
    .def("show_dialog", &easyvr::font_dialog::show_dialog, pybind11::arg("owner"), pybind11::keep_alive<0, 1>(), pybind11::keep_alive<0, 2>());
    pybind11::class_<easyvr::color_dialog, easyvr::dialog_window, pybind11::smart_holder>(module, "color_dialog", pybind11::dynamic_attr())
    .def(pybind11::init<const u32string &>(), pybind11::arg("name"))
    .def_property("color", &easyvr::color_dialog::get_color, &easyvr::color_dialog::set_color)
    .def_property("default_color", &easyvr::color_dialog::get_default_color, &easyvr::color_dialog::set_default_color)
    .def("get_default_color", &easyvr::color_dialog::get_default_color)
    .def("set_default_color", &easyvr::color_dialog::set_default_color)
    .def_property_readonly("accepted", &easyvr::color_dialog::get_accepted)
    .def("show_dialog", &easyvr::color_dialog::show_dialog, pybind11::arg("owner"), pybind11::keep_alive<0, 1>(), pybind11::keep_alive<0, 2>());
    module.def("show_message", pybind11::overload_cast<easyvr::window &, const u32string &, const u32string &, easyvr::messagebox_button_set_t, easyvr::messagebox_icon_t>(&easyvr::messagebox::show), pybind11::arg("owner"), pybind11::arg("message"), pybind11::arg("title") = U"", pybind11::arg("button_set") = easyvr::messagebox_button_set_t::ok, pybind11::arg("icon") = easyvr::messagebox_icon_t::information, pybind11::keep_alive<0, 1>());
    module.def("show_input", pybind11::overload_cast<easyvr::window &, const u32string &, const u32string &, const u32string &>(&easyvr::inputbox::show), pybind11::arg("owner"), pybind11::arg("prompt"), pybind11::arg("title") = U"", pybind11::arg("initial_text") = U"", pybind11::keep_alive<0, 1>());
}