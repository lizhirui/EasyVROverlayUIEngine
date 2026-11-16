#include "python_dialog_binding.h"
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

    easyvrui::REQUIRE(pybind11::isinstance<pybind11::int_>(value) && !pybind11::isinstance<pybind11::bool_>(value), easyvrui::error_key_t::property_type_mismatch, "color");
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
    pybind11::enum_<easyvrui::messagebox_result_t>(module, "messagebox_result")
    .value("none", easyvrui::messagebox_result_t::none)
    .value("ok", easyvrui::messagebox_result_t::ok)
    .value("cancel", easyvrui::messagebox_result_t::cancel)
    .value("yes", easyvrui::messagebox_result_t::yes)
    .value("no", easyvrui::messagebox_result_t::no)
    .value("retry", easyvrui::messagebox_result_t::retry)
    .value("abort", easyvrui::messagebox_result_t::abort)
    .value("ignore", easyvrui::messagebox_result_t::ignore);
    pybind11::class_<easyvrui::file_filter_t>(module, "file_filter")
    .def(pybind11::init<>())

    .def(pybind11::init([](const u32string &name, const vector<u32string> &pattern_list)
    {
        return easyvrui::file_filter_t{name, pattern_list};
    }),
    pybind11::arg("name"), pybind11::arg("pattern_list"))
    .def_readwrite("name", &easyvrui::file_filter_t::name)
    .def_readwrite("pattern_list", &easyvrui::file_filter_t::pattern_list);
    pybind11::class_<easyvrui::file_dialog_option_t>(module, "file_dialog_option")
    .def(pybind11::init<>())
    .def_readwrite("title", &easyvrui::file_dialog_option_t::title)
    .def_readwrite("confirm_text", &easyvrui::file_dialog_option_t::confirm_text)
    .def_property("directory", [](const easyvrui::file_dialog_option_t &self) -> pybind11::object
    {
        return self.directory.empty() ? pybind11::none() : pybind11::cast(self.directory);
    },

    [](easyvrui::file_dialog_option_t &self, pybind11::object value)
    {
        self.directory = value.is_none() ? filesystem::path{} : value.cast<filesystem::path>();
    })

    .def_readwrite("filename", &easyvrui::file_dialog_option_t::filename)
    .def_readwrite("filter_list", &easyvrui::file_dialog_option_t::filter_list)
    .def_readwrite("filter_index", &easyvrui::file_dialog_option_t::filter_index)
    .def_readwrite("on_directory_changed", &easyvrui::file_dialog_option_t::on_directory_changed)
    .def_readwrite("on_filter_index_changed", &easyvrui::file_dialog_option_t::on_filter_index_changed);
    pybind11::class_<easyvrui::file_open_dialog_option_t, easyvrui::file_dialog_option_t>(module, "file_open_dialog_option")
    .def(pybind11::init<>())
    .def_readwrite("multi_select", &easyvrui::file_open_dialog_option_t::multi_select);
    pybind11::class_<easyvrui::file_save_dialog_option_t, easyvrui::file_dialog_option_t>(module, "file_save_dialog_option")
    .def(pybind11::init<>())
    .def_readwrite("default_extension", &easyvrui::file_save_dialog_option_t::default_extension)
    .def_readwrite("confirm_overwrite", &easyvrui::file_save_dialog_option_t::confirm_overwrite);
    module.def("messagebox", pybind11::overload_cast<const u32string &, const u32string &, easyvrui::messagebox_button_set_t, easyvrui::messagebox_result_t, easyvrui::window *, easyvrui::messagebox_icon_t>(&easyvrui::messagebox), pybind11::arg("message"), pybind11::arg("title") = U"", pybind11::arg("button_set") = easyvrui::messagebox_button_set_t::ok, pybind11::arg("default_button") = easyvrui::messagebox_result_t::none, pybind11::arg("owner") = nullptr, pybind11::arg("icon") = easyvrui::messagebox_icon_t::information, pybind11::call_guard<pybind11::gil_scoped_release>());
    pybind11::class_<easyvrui::messagebox_button_t>(module, "messagebox_button")

    .def(pybind11::init([](const u32string &name, const u32string &text)
    {
        return easyvrui::messagebox_button_t{name, text};
    }),
    pybind11::arg("name") = U"", pybind11::arg("text") = U"")
    .def_readwrite("name", &easyvrui::messagebox_button_t::name)
    .def_readwrite("text", &easyvrui::messagebox_button_t::text);
    module.def("messagebox", pybind11::overload_cast<const u32string &, const u32string &, const vector<easyvrui::messagebox_button_t> &, const u32string &, easyvrui::window *, easyvrui::messagebox_icon_t>(&easyvrui::messagebox), pybind11::arg("message"), pybind11::arg("title"), pybind11::arg("button_list"), pybind11::arg("default_button_name") = U"", pybind11::arg("owner") = nullptr, pybind11::arg("icon") = easyvrui::messagebox_icon_t::information, pybind11::call_guard<pybind11::gil_scoped_release>());
    module.def("inputbox", &easyvrui::inputbox, pybind11::arg("prompt"), pybind11::arg("title") = U"", pybind11::arg("initial_text") = U"", pybind11::arg("owner") = nullptr, pybind11::arg("max_length") = uint64_t{0u}, pybind11::call_guard<pybind11::gil_scoped_release>());

    module.def("color_dialog", [](pybind11::object color, const u32string &title, easyvrui::window *owner, pybind11::object default_color)
    {
        uint32_t initial = get_color(color);
        optional<uint32_t> reset = default_color.is_none() ? nullopt : optional<uint32_t>{get_color(default_color)};
        pybind11::gil_scoped_release release;
        return easyvrui::color_dialog(initial, title, owner, reset);
    },
    pybind11::arg("color"), pybind11::arg("title") = U"", pybind11::arg("owner") = nullptr, pybind11::arg("default_color") = pybind11::none());
    module.def("font_dialog", &easyvrui::font_dialog, pybind11::arg("font") = easyvrui::font_t{}, pybind11::arg("title") = U"", pybind11::arg("owner") = nullptr, pybind11::arg("default_font") = pybind11::none(), pybind11::call_guard<pybind11::gil_scoped_release>());
    module.def("file_open_dialog", &easyvrui::file_open_dialog, pybind11::arg("option") = easyvrui::file_open_dialog_option_t{}, pybind11::arg("owner") = nullptr, pybind11::call_guard<pybind11::gil_scoped_release>());
    module.def("file_save_dialog", &easyvrui::file_save_dialog, pybind11::arg("option") = easyvrui::file_save_dialog_option_t{}, pybind11::arg("owner") = nullptr, pybind11::call_guard<pybind11::gil_scoped_release>());

    module.def("file_open_dialog", [](const u32string &title, pybind11::object directory, const u32string &filename, const vector<easyvrui::file_filter_t> &filter_list, size_t filter_index, bool multi_select, easyvrui::window *owner, function<void(const filesystem::path &)> on_directory_changed, function<void(size_t)> on_filter_index_changed, const u32string &confirm_text)
    {
        easyvrui::file_open_dialog_option_t option;
        option.title = title;
        option.confirm_text = confirm_text;
        option.directory = directory.is_none() ? filesystem::path{} : directory.cast<filesystem::path>();
        option.filename = filename;
        option.filter_list = filter_list;
        option.filter_index = filter_index;
        option.on_directory_changed = on_directory_changed;
        option.on_filter_index_changed = on_filter_index_changed;
        option.multi_select = multi_select;
        pybind11::gil_scoped_release release;
        return easyvrui::file_open_dialog(option, owner);
    },
    pybind11::kw_only(), pybind11::arg("title") = U"", pybind11::arg("directory") = pybind11::none(), pybind11::arg("filename") = U"", pybind11::arg("filter_list") = vector<easyvrui::file_filter_t>{}, pybind11::arg("filter_index") = size_t{0u}, pybind11::arg("multi_select") = false, pybind11::arg("owner") = nullptr, pybind11::arg("on_directory_changed") = pybind11::none(), pybind11::arg("on_filter_index_changed") = pybind11::none(), pybind11::arg("confirm_text") = U"");

    module.def("file_save_dialog", [](const u32string &title, pybind11::object directory, const u32string &filename, const vector<easyvrui::file_filter_t> &filter_list, size_t filter_index, const u32string &default_extension, bool confirm_overwrite, easyvrui::window *owner, function<void(const filesystem::path &)> on_directory_changed, function<void(size_t)> on_filter_index_changed, const u32string &confirm_text)
    {
        easyvrui::file_save_dialog_option_t option;
        option.title = title;
        option.confirm_text = confirm_text;
        option.directory = directory.is_none() ? filesystem::path{} : directory.cast<filesystem::path>();
        option.filename = filename;
        option.filter_list = filter_list;
        option.filter_index = filter_index;
        option.on_directory_changed = on_directory_changed;
        option.on_filter_index_changed = on_filter_index_changed;
        option.default_extension = default_extension;
        option.confirm_overwrite = confirm_overwrite;
        pybind11::gil_scoped_release release;
        return easyvrui::file_save_dialog(option, owner);
    },
    pybind11::kw_only(), pybind11::arg("title") = U"", pybind11::arg("directory") = pybind11::none(), pybind11::arg("filename") = U"", pybind11::arg("filter_list") = vector<easyvrui::file_filter_t>{}, pybind11::arg("filter_index") = size_t{0u}, pybind11::arg("default_extension") = U"", pybind11::arg("confirm_overwrite") = true, pybind11::arg("owner") = nullptr, pybind11::arg("on_directory_changed") = pybind11::none(), pybind11::arg("on_filter_index_changed") = pybind11::none(), pybind11::arg("confirm_text") = U"");
}