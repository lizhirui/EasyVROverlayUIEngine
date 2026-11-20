#include "python_public_value_binding.h"
#include "python_diagnostic_binding.h"
#include "python_error.h"
#include "python_property_binding.h"
#include "easyvrui/application_catalog.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/error_diagnostic.h"
#include "easyvrui/common/keyboard_key.h"
#include "easyvrui/common/value.h"
#include "easyvrui/control/grid.h"
#include "easyvrui/control/listview.h"
#include "easyvrui/control/reference_object.h"
#include "easyvrui/geometry/vec3.h"
#include "easyvrui/input/input_provider.h"
#include "easyvrui/localization/error.h"
#include "easyvrui/localization/language_pack.h"
#include <pybind11/operators.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace py = pybind11;
using namespace std;

void python_public_value_binding::bind_reference_value(py::module_ &module)
{
    py::enum_<easyvrui::reference_object_type_t>(module, "reference_object_type")
    .value("world", easyvrui::reference_object_type_t::world)
    .value("body", easyvrui::reference_object_type_t::body)
    .value("head", easyvrui::reference_object_type_t::head)
    .value("left", easyvrui::reference_object_type_t::left)
    .value("right", easyvrui::reference_object_type_t::right);
    py::class_<easyvrui::reference_object_t>(module, "reference_object")
    .def(py::init<>())

    .def(py::init([](easyvrui::reference_object_type_t type)
    {
        return easyvrui::reference_object_t{type};
    }),
    py::arg("type"))
    .def_readwrite("type", &easyvrui::reference_object_t::type)
    .def("__eq__", [](const easyvrui::reference_object_t &self, py::handle other) -> py::object
    {
        if(py::isinstance<easyvrui::reference_object_t>(other))
        {
            return py::bool_(self == other.cast<easyvrui::reference_object_t>());
        }

        return py::reinterpret_borrow<py::object>(Py_NotImplemented);
    },
    py::is_operator())

    .def("__str__", [](const easyvrui::reference_object_t &self)
    {
        return easyvrui::get_reference_object_type_name(self.type);
    });

    module.def("get_reference_object_type_name", &easyvrui::get_reference_object_type_name, py::arg("value"));
    module.def("parse_reference_object_type", &easyvrui::parse_reference_object_type, py::arg("value"));
}

void python_public_value_binding::bind_keyboard_value(py::module_ &module)
{
    py::enum_<easyvrui::keyboard_key_t>(module, "keyboard_key")
    .value("unknown", easyvrui::keyboard_key_t::unknown)
    .value("backquote", easyvrui::keyboard_key_t::backquote)
    .value("backspace", easyvrui::keyboard_key_t::backspace)
    .value("tab", easyvrui::keyboard_key_t::tab)
    .value("enter", easyvrui::keyboard_key_t::enter)
    .value("control", easyvrui::keyboard_key_t::control)
    .value("left_control", easyvrui::keyboard_key_t::left_control)
    .value("right_control", easyvrui::keyboard_key_t::right_control)
    .value("shift", easyvrui::keyboard_key_t::shift)
    .value("left_shift", easyvrui::keyboard_key_t::left_shift)
    .value("right_shift", easyvrui::keyboard_key_t::right_shift)
    .value("alt", easyvrui::keyboard_key_t::alt)
    .value("left_alt", easyvrui::keyboard_key_t::left_alt)
    .value("right_alt", easyvrui::keyboard_key_t::right_alt)
    .value("meta", easyvrui::keyboard_key_t::meta)
    .value("left_meta", easyvrui::keyboard_key_t::left_meta)
    .value("right_meta", easyvrui::keyboard_key_t::right_meta)
    .value("pause", easyvrui::keyboard_key_t::pause)
    .value("escape", easyvrui::keyboard_key_t::escape)
    .value("space", easyvrui::keyboard_key_t::space)
    .value("left", easyvrui::keyboard_key_t::left)
    .value("right", easyvrui::keyboard_key_t::right)
    .value("up", easyvrui::keyboard_key_t::up)
    .value("down", easyvrui::keyboard_key_t::down)
    .value("home", easyvrui::keyboard_key_t::home)
    .value("end", easyvrui::keyboard_key_t::end)
    .value("page_up", easyvrui::keyboard_key_t::page_up)
    .value("page_down", easyvrui::keyboard_key_t::page_down)
    .value("insert", easyvrui::keyboard_key_t::insert)
    .value("delete_key", easyvrui::keyboard_key_t::delete_key)
    .value("caps_lock", easyvrui::keyboard_key_t::caps_lock)
    .value("num_lock", easyvrui::keyboard_key_t::num_lock)
    .value("scroll_lock", easyvrui::keyboard_key_t::scroll_lock)
    .value("menu", easyvrui::keyboard_key_t::menu)
    .value("f1", easyvrui::keyboard_key_t::f1)
    .value("f2", easyvrui::keyboard_key_t::f2)
    .value("f3", easyvrui::keyboard_key_t::f3)
    .value("f4", easyvrui::keyboard_key_t::f4)
    .value("f5", easyvrui::keyboard_key_t::f5)
    .value("f6", easyvrui::keyboard_key_t::f6)
    .value("f7", easyvrui::keyboard_key_t::f7)
    .value("f8", easyvrui::keyboard_key_t::f8)
    .value("f9", easyvrui::keyboard_key_t::f9)
    .value("f10", easyvrui::keyboard_key_t::f10)
    .value("f11", easyvrui::keyboard_key_t::f11)
    .value("f12", easyvrui::keyboard_key_t::f12)
    .value("f13", easyvrui::keyboard_key_t::f13)
    .value("f14", easyvrui::keyboard_key_t::f14)
    .value("f15", easyvrui::keyboard_key_t::f15)
    .value("f16", easyvrui::keyboard_key_t::f16)
    .value("f17", easyvrui::keyboard_key_t::f17)
    .value("f18", easyvrui::keyboard_key_t::f18)
    .value("f19", easyvrui::keyboard_key_t::f19)
    .value("f20", easyvrui::keyboard_key_t::f20)
    .value("f21", easyvrui::keyboard_key_t::f21)
    .value("f22", easyvrui::keyboard_key_t::f22)
    .value("f23", easyvrui::keyboard_key_t::f23)
    .value("f24", easyvrui::keyboard_key_t::f24);
    py::class_<easyvrui::keyboard_modifier_t>(module, "keyboard_modifier")
    .def(py::init<bool, bool, bool, bool>(), py::arg("ctrl") = false, py::arg("shift") = false, py::arg("alt") = false, py::arg("meta") = false)
    .def_readwrite("ctrl", &easyvrui::keyboard_modifier_t::ctrl)
    .def_readwrite("shift", &easyvrui::keyboard_modifier_t::shift)
    .def_readwrite("alt", &easyvrui::keyboard_modifier_t::alt)
    .def_readwrite("meta", &easyvrui::keyboard_modifier_t::meta);

    module.def("parse_keyboard_key", [](const u32string &text)
    {
        return easyvrui::parse_keyboard_key(u32string_view(text));
    },
    py::arg("text"));
}

void python_public_value_binding::bind_application_value(py::module_ &module)
{
    py::enum_<easyvrui::application_category_t>(module, "application_category")
    .value("application", easyvrui::application_category_t::application)
    .value("ime", easyvrui::application_category_t::ime)
    .value("layout", easyvrui::application_category_t::layout)
    .value("desktop", easyvrui::application_category_t::desktop);
    py::enum_<easyvrui::application_runtime_t>(module, "application_runtime")
    .value("native", easyvrui::application_runtime_t::native)
    .value("python", easyvrui::application_runtime_t::python);
    py::class_<easyvrui::application_entry_t>(module, "application_entry")
    .def(py::init<>())
    .def_readwrite("id", &easyvrui::application_entry_t::id)
    .def_readwrite("name", &easyvrui::application_entry_t::name)
    .def_property("icon_path", [](const easyvrui::application_entry_t &self) -> py::object
    {
        return self.icon_path.empty() ? py::none() : py::cast(self.icon_path);
    },

    [](easyvrui::application_entry_t &self, py::object value)
    {
        self.icon_path = value.is_none() ? filesystem::path{} : value.cast<filesystem::path>();
    })

    .def_property("icon_data", [](const easyvrui::application_entry_t &self)
    {
        return py::bytes(reinterpret_cast<const char *>(self.icon_data.data()), self.icon_data.size());
    },

    [](easyvrui::application_entry_t &self, const py::bytes &value)
    {
        string data = value;
        self.icon_data.assign(data.begin(), data.end());
    })

    .def_property("executable", [](const easyvrui::application_entry_t &self) -> py::object
    {
        return self.executable.empty() ? py::none() : py::cast(self.executable);
    },

    [](easyvrui::application_entry_t &self, py::object value)
    {
        self.executable = value.is_none() ? filesystem::path{} : value.cast<filesystem::path>();
    })

    .def_readwrite("runtime", &easyvrui::application_entry_t::runtime)
    .def_property("script", [](const easyvrui::application_entry_t &self) -> py::object
    {
        return self.script.empty() ? py::none() : py::cast(self.script);
    },

    [](easyvrui::application_entry_t &self, py::object value)
    {
        self.script = value.is_none() ? filesystem::path{} : value.cast<filesystem::path>();
    })

    .def_readwrite("argument_list", &easyvrui::application_entry_t::argument_list)
    .def_readwrite("category", &easyvrui::application_entry_t::category);
    module.def("read_application_entry", &easyvrui::read_application_entry, py::arg("manifest_path"), py::arg("language") = U"");
}

void python_public_value_binding::bind_language_value(py::module_ &module)
{
    py::enum_<easyvrui::error_key_t>(module, "error_key")
    .value("unknown", easyvrui::error_key_t::unknown)
    .value("owning_thread_required", easyvrui::error_key_t::owning_thread_required)
    .value("callable_required", easyvrui::error_key_t::callable_required)
    .value("candidate_string_sequence", easyvrui::error_key_t::candidate_string_sequence)
    .value("candidate_index_invalid", easyvrui::error_key_t::candidate_index_invalid)
    .value("operation_failed", easyvrui::error_key_t::operation_failed)
    .value("service_disconnected", easyvrui::error_key_t::service_disconnected)
    .value("service_request_timeout", easyvrui::error_key_t::service_request_timeout)
    .value("number_required", easyvrui::error_key_t::number_required)
    .value("finite_number_required", easyvrui::error_key_t::finite_number_required)
    .value("unsigned_integer_required", easyvrui::error_key_t::unsigned_integer_required)
    .value("three_component_required", easyvrui::error_key_t::three_component_required)
    .value("name_invalid", easyvrui::error_key_t::name_invalid)
    .value("duplicate_property", easyvrui::error_key_t::duplicate_property)
    .value("unknown_property", easyvrui::error_key_t::unknown_property)
    .value("property_type_mismatch", easyvrui::error_key_t::property_type_mismatch)
    .value("duplicate_control_name", easyvrui::error_key_t::duplicate_control_name)
    .value("duplicate_tabpage_name", easyvrui::error_key_t::duplicate_tabpage_name)
    .value("event_data_object_required", easyvrui::error_key_t::event_data_object_required)
    .value("object_disposed", easyvrui::error_key_t::object_disposed)
    .value("window_activation_failed", easyvrui::error_key_t::window_activation_failed)
    .value("control_focus_failed", easyvrui::error_key_t::control_focus_failed)
    .value("client_mismatch", easyvrui::error_key_t::client_mismatch)
    .value("control_has_parent", easyvrui::error_key_t::control_has_parent)
    .value("cyclic_control_hierarchy", easyvrui::error_key_t::cyclic_control_hierarchy)
    .value("cyclic_reference_object", easyvrui::error_key_t::cyclic_reference_object)
    .value("cyclic_json_container", easyvrui::error_key_t::cyclic_json_container)
    .value("control_not_in_container", easyvrui::error_key_t::control_not_in_container)
    .value("item_not_in_collection", easyvrui::error_key_t::item_not_in_collection)
    .value("item_index_out_of_range", easyvrui::error_key_t::item_index_out_of_range)
    .value("selected_item_index_out_of_range", easyvrui::error_key_t::selected_item_index_out_of_range)
    .value("selected_tab_index_out_of_range", easyvrui::error_key_t::selected_tab_index_out_of_range)
    .value("positive_rect_required", easyvrui::error_key_t::positive_rect_required)
    .value("positive_row_height_required", easyvrui::error_key_t::positive_row_height_required)
    .value("positive_tab_size_required", easyvrui::error_key_t::positive_tab_size_required)
    .value("font_family_invalid", easyvrui::error_key_t::font_family_invalid)
    .value("font_size_invalid", easyvrui::error_key_t::font_size_invalid)
    .value("title_font_family_invalid", easyvrui::error_key_t::title_font_family_invalid)
    .value("title_font_size_invalid", easyvrui::error_key_t::title_font_size_invalid)
    .value("tab_font_family_invalid", easyvrui::error_key_t::tab_font_family_invalid)
    .value("tab_font_size_invalid", easyvrui::error_key_t::tab_font_size_invalid)
    .value("physical_scale_invalid", easyvrui::error_key_t::physical_scale_invalid)
    .value("curvature_invalid", easyvrui::error_key_t::curvature_invalid)
    .value("position_invalid", easyvrui::error_key_t::position_invalid)
    .value("rotation_invalid", easyvrui::error_key_t::rotation_invalid)
    .value("combobox_item_required", easyvrui::error_key_t::combobox_item_required)
    .value("invalid_dialog_owner", easyvrui::error_key_t::invalid_dialog_owner)
    .value("invalid_reference_object_type", easyvrui::error_key_t::invalid_reference_object_type)
    .value("reference_not_tracked", easyvrui::error_key_t::reference_not_tracked)
    .value("unknown_reference_object", easyvrui::error_key_t::unknown_reference_object)
    .value("invalid_reference_owner", easyvrui::error_key_t::invalid_reference_owner)
    .value("control_required", easyvrui::error_key_t::control_required)
    .value("tabpage_required", easyvrui::error_key_t::tabpage_required)
    .value("page_list_required", easyvrui::error_key_t::page_list_required)
    .value("invalid_rotation", easyvrui::error_key_t::invalid_rotation)
    .value("zero_direction", easyvrui::error_key_t::zero_direction)
    .value("invalid_utf8_leading_byte", easyvrui::error_key_t::invalid_utf8_leading_byte)
    .value("invalid_utf8_continuation_byte", easyvrui::error_key_t::invalid_utf8_continuation_byte)
    .value("truncated_utf8", easyvrui::error_key_t::truncated_utf8)
    .value("overlong_utf8", easyvrui::error_key_t::overlong_utf8)
    .value("invalid_utf8_scalar", easyvrui::error_key_t::invalid_utf8_scalar)
    .value("invalid_utf32_scalar", easyvrui::error_key_t::invalid_utf32_scalar)
    .value("truncated_utf16_surrogate", easyvrui::error_key_t::truncated_utf16_surrogate)
    .value("invalid_utf16_surrogate", easyvrui::error_key_t::invalid_utf16_surrogate)
    .value("invalid_utf16_low_surrogate", easyvrui::error_key_t::invalid_utf16_low_surrogate)
    .value("event_handler_null", easyvrui::error_key_t::event_handler_null)
    .value("window_render_failed", easyvrui::error_key_t::window_render_failed)
    .value("service_stopped", easyvrui::error_key_t::service_stopped)
    .value("window_closing", easyvrui::error_key_t::window_closing)
    .value("window_closed", easyvrui::error_key_t::window_closed)
    .value("invalid_drawing_coordinate", easyvrui::error_key_t::invalid_drawing_coordinate)
    .value("invalid_drawing_radius", easyvrui::error_key_t::invalid_drawing_radius)
    .value("invalid_drawing_thickness", easyvrui::error_key_t::invalid_drawing_thickness)
    .value("invalid_drawing_opacity", easyvrui::error_key_t::invalid_drawing_opacity)
    .value("invalid_drawing_rectangle", easyvrui::error_key_t::invalid_drawing_rectangle)
    .value("invalid_drawing_image", easyvrui::error_key_t::invalid_drawing_image)
    .value("drawing_image_size_overflow", easyvrui::error_key_t::drawing_image_size_overflow)
    .value("invalid_drawing_path", easyvrui::error_key_t::invalid_drawing_path)
    .value("invalid_input_provider_role", easyvrui::error_key_t::invalid_input_provider_role)
    .value("language_pack_unavailable", easyvrui::error_key_t::language_pack_unavailable)
    .value("language_pack_object_required", easyvrui::error_key_t::language_pack_object_required)
    .value("language_value_text_required", easyvrui::error_key_t::language_value_text_required)
    .value("language_key_unavailable", easyvrui::error_key_t::language_key_unavailable)
    .value("invalid_base64", easyvrui::error_key_t::invalid_base64)
    .value("base64_size_overflow", easyvrui::error_key_t::base64_size_overflow)
    .value("desktop_open_failed", easyvrui::error_key_t::desktop_open_failed)
    .value("grid_value_required", easyvrui::error_key_t::grid_value_required)
    .value("grid_boolean_required", easyvrui::error_key_t::grid_boolean_required)
    .value("grid_integer_required", easyvrui::error_key_t::grid_integer_required)
    .value("grid_finite_number_required", easyvrui::error_key_t::grid_finite_number_required)
    .value("grid_cell_type_mismatch", easyvrui::error_key_t::grid_cell_type_mismatch)
    .value("grid_provider_read_only", easyvrui::error_key_t::grid_provider_read_only)
    .value("grid_value_rejected", easyvrui::error_key_t::grid_value_rejected)
    .value("grid_value_type_required", easyvrui::error_key_t::grid_value_type_required)
    .value("grid_write_result_invalid", easyvrui::error_key_t::grid_write_result_invalid)
    .value("process_launch_failed", easyvrui::error_key_t::process_launch_failed);
    py::enum_<easyvrui::language_key_t>(module, "language_key")
    .value("unknown", easyvrui::language_key_t::unknown)
    .value("service_disconnected", easyvrui::language_key_t::service_disconnected)
    .value("operation_failed", easyvrui::language_key_t::operation_failed)
    .value("invalid_utf32_scalar", easyvrui::language_key_t::invalid_utf32_scalar)
    .value("winsock_initialization_failed", easyvrui::language_key_t::winsock_initialization_failed)
    .value("service_connection_failed", easyvrui::language_key_t::service_connection_failed)
    .value("invalid_frame_length", easyvrui::language_key_t::invalid_frame_length)
    .value("json_object_required", easyvrui::language_key_t::json_object_required)
    .value("invalid_outgoing_frame_size", easyvrui::language_key_t::invalid_outgoing_frame_size)
    .value("socket_wait_failed", easyvrui::language_key_t::socket_wait_failed)
    .value("accepted_connection_configuration_failed", easyvrui::language_key_t::accepted_connection_configuration_failed)
    .value("service_connection_cancelled", easyvrui::language_key_t::service_connection_cancelled)
    .value("service_identity_mismatch", easyvrui::language_key_t::service_identity_mismatch)
    .value("tls_operation_failed", easyvrui::language_key_t::tls_operation_failed)
    .value("authentication_failed", easyvrui::language_key_t::authentication_failed)
    .value("invalid_session", easyvrui::language_key_t::invalid_session)
    .value("heartbeat_timeout", easyvrui::language_key_t::heartbeat_timeout)
    .value("remote_service_unavailable", easyvrui::language_key_t::remote_service_unavailable)
    .value("service_startup_timeout", easyvrui::language_key_t::service_startup_timeout)
    .value("executable_location_failed", easyvrui::language_key_t::executable_location_failed)
    .value("native_service_required", easyvrui::language_key_t::native_service_required)
    .value("native_service_start_failed", easyvrui::language_key_t::native_service_start_failed);
    py::class_<easyvrui::language_pack>(module, "language_pack")
    .def_property_readonly_static("current", [](py::object) -> easyvrui::language_pack &
    {
        return easyvrui::language_pack::get_current();
    },
    py::return_value_policy::reference)
    .def_static("load_directory", &easyvrui::language_pack::load_directory, py::arg("path"))
    .def_property("locale", &easyvrui::language_pack::get_code, &easyvrui::language_pack::select_language)
    .def_property_readonly("available_locale_list", &easyvrui::language_pack::get_available_locale_list)
    .def_property_readonly("key_list", &easyvrui::language_pack::get_key_list)
    .def("__len__", &easyvrui::language_pack::get_size)

    .def("__contains__", [](const easyvrui::language_pack &pack, const u32string &key)
    {
        return pack.find_text(key).has_value();
    })

    .def("__getitem__", [](const easyvrui::language_pack &pack, const u32string &key)
    {
        auto value = pack.find_text(key);

        if(!value)
        {
            throw py::key_error(py::cast(key).cast<string>());
        }

        return *value;
    })

    .def("format", [](const easyvrui::language_pack &pack, const string &key, const py::args &argument_list)
    {
        vector<string> value_list;
        value_list.reserve(argument_list.size());

        for(py::handle value : argument_list)
        {
            value_list.push_back(py::str(value).cast<string>());
        }

        return pack.get_message(key, value_list);
    },
    py::arg("key"));

    module.def("get_language_key", [](easyvrui::error_key_t key)
    {
        return string(easyvrui::get_language_key(key));
    },
    py::arg("key"));

    module.def("get_language_key", [](easyvrui::language_key_t key)
    {
        return string(easyvrui::get_language_key(key));
    },
    py::arg("key"));
    module.def("get_localized_error", &easyvrui::get_localized_error, py::arg("key"), py::arg("argument_list") = vector<string>{});
}

void python_public_value_binding::bind_value_operation(py::module_ &module)
{
    auto vector = py::reinterpret_borrow<py::class_<easyvrui::vec3_t>>(module.attr("vec3"));
    vector.def_static("is_equal", &easyvrui::vec3_t::is_equal, py::arg("left"), py::arg("right"));
    auto provider = py::reinterpret_borrow<py::class_<easyvrui::provider_info_t>>(module.attr("provider_info"));
    provider.def(py::self == py::self);
    module.attr("font").attr("DEFAULT_SIZE") = easyvrui::font_t::DEFAULT_SIZE;
    module.attr("grid_column").attr("DEFAULT_WIDTH") = easyvrui::grid_column_t::DEFAULT_WIDTH;
    module.attr("listview_column").attr("DEFAULT_WIDTH") = easyvrui::listview_column::DEFAULT_WIDTH;
}

void python_public_value_binding::bind_type_list(py::module_ &module)
{
    bind_reference_value(module);
    bind_keyboard_value(module);
    bind_application_value(module);
    bind_language_value(module);
    bind_value_operation(module);
    python_diagnostic_binding::bind_type_list(module);
}