#include "python_dialog_binding.h"
#include "python_requirement.h"
#include "easyvrui/dialog/messagebox.h"
#include "easyvrui/dialog/inputbox.h"
#include "easyvrui/dialog/color_dialog.h"
#include "easyvrui/dialog/font_dialog.h"
#include "easyvrui/dialog/file_open_dialog.h"
#include "easyvrui/dialog/file_save_dialog.h"
#include "easyvrui/control/window.h"
#include "easyvrui/common/color.h"
#include "easyvrui/common/error.h"
#include <pybind11/functional.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace std;

uint32_t python_dialog_binding::get_color(pybind11::handle value)
{
    if(pybind11::isinstance<easyvrui::color_t>(value))
    {
        return value.cast<easyvrui::color_t>().value;
    }

    PYTHON_REQUIRE(pybind11::isinstance<pybind11::int_>(value) && !pybind11::isinstance<pybind11::bool_>(value), easyvrui::error_key_t::property_type_mismatch, "color");
    return value.cast<uint32_t>();
}

void python_dialog_binding::bind_type_list(pybind11::module_ &module)
{
    pybind11::enum_<easyvrui::messagebox_icon_t>(module, "messagebox_icon")
    .value("none", easyvrui::messagebox_icon_t::none)
    .value("information", easyvrui::messagebox_icon_t::information)
    .value("warning", easyvrui::messagebox_icon_t::warning)
    .value("error", easyvrui::messagebox_icon_t::error)
    .value("question", easyvrui::messagebox_icon_t::question);
    pybind11::enum_<easyvrui::messagebox_button_set_t>(module, "messagebox_button_set")
    .value("ok", easyvrui::messagebox_button_set_t::ok)
    .value("ok_cancel", easyvrui::messagebox_button_set_t::ok_cancel)
    .value("yes_no", easyvrui::messagebox_button_set_t::yes_no)
    .value("yes_no_cancel", easyvrui::messagebox_button_set_t::yes_no_cancel)
    .value("retry_cancel", easyvrui::messagebox_button_set_t::retry_cancel)
    .value("abort_retry_ignore", easyvrui::messagebox_button_set_t::abort_retry_ignore);
    pybind11::enum_<easyvrui::dialog_result_t>(module, "dialog_result")
    .value("none", easyvrui::dialog_result_t::none)
    .value("ok", easyvrui::dialog_result_t::ok)
    .value("cancel", easyvrui::dialog_result_t::cancel)
    .value("yes", easyvrui::dialog_result_t::yes)
    .value("no", easyvrui::dialog_result_t::no)
    .value("retry", easyvrui::dialog_result_t::retry)
    .value("abort", easyvrui::dialog_result_t::abort)
    .value("ignore", easyvrui::dialog_result_t::ignore);
    pybind11::class_<easyvrui::file_filter_t>(module, "file_filter")

    .def(pybind11::init([](const u32string &name, const vector<u32string> &pattern_list)
    {
        return easyvrui::file_filter_t{name, pattern_list};
    }),
    pybind11::arg("name") = U"", pybind11::arg("pattern_list") = vector<u32string>{})
    .def_readwrite("name", &easyvrui::file_filter_t::name)
    .def_readwrite("pattern_list", &easyvrui::file_filter_t::pattern_list);
    module.def("messagebox", pybind11::overload_cast<const u32string &, const u32string &, easyvrui::messagebox_button_set_t, easyvrui::messagebox_icon_t, easyvrui::dialog_result_t, easyvrui::window *>(&easyvrui::messagebox), pybind11::arg("message"), pybind11::arg("title") = U"", pybind11::arg("button_set") = easyvrui::messagebox_button_set_t::ok, pybind11::arg("icon") = easyvrui::messagebox_icon_t::none, pybind11::arg("default_button") = easyvrui::dialog_result_t::none, pybind11::arg("owner") = nullptr, pybind11::call_guard<pybind11::gil_scoped_release>());
    module.def("show_messagebox", &easyvrui::show_messagebox, pybind11::arg("message"), pybind11::arg("title"), pybind11::arg("icon"), pybind11::arg("owner"));
    pybind11::class_<easyvrui::messagebox_button_t>(module, "messagebox_button")

    .def(pybind11::init([](const u32string &name, const u32string &text)
    {
        return easyvrui::messagebox_button_t{name, text};
    }),
    pybind11::arg("name") = U"", pybind11::arg("text") = U"")
    .def_readwrite("name", &easyvrui::messagebox_button_t::name)
    .def_readwrite("text", &easyvrui::messagebox_button_t::text);
    module.def("messagebox", pybind11::overload_cast<const u32string &, const u32string &, const vector<easyvrui::messagebox_button_t> &, easyvrui::messagebox_icon_t, const u32string &, easyvrui::window *>(&easyvrui::messagebox), pybind11::arg("message"), pybind11::arg("title"), pybind11::arg("button_list"), pybind11::arg("icon") = easyvrui::messagebox_icon_t::none, pybind11::arg("default_button_name") = U"", pybind11::arg("owner") = nullptr, pybind11::call_guard<pybind11::gil_scoped_release>());
    module.def("inputbox", &easyvrui::inputbox, pybind11::arg("prompt"), pybind11::arg("title") = U"", pybind11::arg("default_text") = U"", pybind11::arg("max_length") = uint64_t{0u}, pybind11::arg("owner") = nullptr, pybind11::call_guard<pybind11::gil_scoped_release>());

    module.def("color_dialog", [](pybind11::object color, const u32string &title, pybind11::object default_color, easyvrui::window *owner)
    {
        uint32_t initial = get_color(color);
        uint32_t reset = get_color(default_color);
        pybind11::gil_scoped_release release;
        return easyvrui::color_dialog(initial, title, reset, owner);
    },
    pybind11::arg("color") = uint32_t{0x000000ffu}, pybind11::arg("title") = U"", pybind11::arg("default_color") = uint32_t{0x000000ffu}, pybind11::arg("owner") = nullptr);
    module.def("font_dialog", &easyvrui::font_dialog, pybind11::arg("font") = easyvrui::font_t{}, pybind11::arg("title") = U"", pybind11::arg("default_font") = easyvrui::font_t{}, pybind11::arg("owner") = nullptr, pybind11::call_guard<pybind11::gil_scoped_release>());

    module.def("file_open_dialog", [](const u32string &title, pybind11::object initial_directory, const u32string &initial_filename, const vector<easyvrui::file_filter_t> &filter_list, size_t filter_index, bool multi_select, const u32string &confirm_text, easyvrui::window *owner, function<void(const filesystem::path &)> directory_changed, function<void(size_t)> filter_changed)
    {
        auto directory = initial_directory.is_none() ? filesystem::path{} : initial_directory.cast<filesystem::path>();
        pybind11::gil_scoped_release release;
        return easyvrui::file_open_dialog(title, directory, initial_filename, filter_list, filter_index, multi_select, confirm_text, owner, directory_changed, filter_changed);
    },
    pybind11::arg("title") = U"", pybind11::arg("initial_directory") = pybind11::none(), pybind11::arg("initial_filename") = U"", pybind11::arg("filter_list") = vector<easyvrui::file_filter_t>{}, pybind11::arg("filter_index") = size_t{0u}, pybind11::arg("multi_select") = false, pybind11::arg("confirm_text") = U"", pybind11::arg("owner") = nullptr, pybind11::arg("directory_changed") = pybind11::none(), pybind11::arg("filter_changed") = pybind11::none());

    module.def("file_save_dialog", [](const u32string &title, pybind11::object initial_directory, const u32string &initial_filename, const vector<easyvrui::file_filter_t> &filter_list, size_t filter_index, const u32string &default_extension, bool confirm_overwrite, const u32string &confirm_text, easyvrui::window *owner, function<void(const filesystem::path &)> directory_changed, function<void(size_t)> filter_changed)
    {
        auto directory = initial_directory.is_none() ? filesystem::path{} : initial_directory.cast<filesystem::path>();
        pybind11::gil_scoped_release release;
        return easyvrui::file_save_dialog(title, directory, initial_filename, filter_list, filter_index, default_extension, confirm_overwrite, confirm_text, owner, directory_changed, filter_changed);
    },
    pybind11::arg("title") = U"", pybind11::arg("initial_directory") = pybind11::none(), pybind11::arg("initial_filename") = U"", pybind11::arg("filter_list") = vector<easyvrui::file_filter_t>{}, pybind11::arg("filter_index") = size_t{0u}, pybind11::arg("default_extension") = U"", pybind11::arg("confirm_overwrite") = true, pybind11::arg("confirm_text") = U"", pybind11::arg("owner") = nullptr, pybind11::arg("directory_changed") = pybind11::none(), pybind11::arg("filter_changed") = pybind11::none());
}