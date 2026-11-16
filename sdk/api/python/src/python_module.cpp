#include "python_module.h"
#include "python_diagnostic_binding.h"
#include "python_public_value_binding.h"
#include "python_public_control_binding.h"
#include "_internal/binding_support.h"
#include "primitive_binding.h"
#include "python_blank_binding.h"
#include "python_collection_binding.h"
#include "python_control_registration.h"
#include "python_menu_binding.h"
#include "python_dialog_binding.h"
#include "python_drawing_resource_binding.h"
#include "python_error.h"
#include "python_event_binding.h"
#include "python_input.h"
#include "python_grid_binding.h"
#include "python_listview_binding.h"
#include "python_property_binding.h"
#include "python_rect.h"
#include "python_render_context.h"
#include "python_value_binding.h"
#include "easyvrui/application.h"
#include "easyvrui/application_catalog.h"
#include "easyvrui/client/dialog_future.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/control/tabcontrol.h"
#include "easyvrui/control/window.h"
#include "easyvrui/input/input_provider.h"
#include "easyvrui/localization/error.h"
#include "easyvrui/localization/language_pack.h"
#include "easyvrui/localization/request_error.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

using namespace std;

shared_ptr<pybind11::object> python_module::retain_completion(pybind11::object completion)
{
    if(PyCallable_Check(completion.ptr()) == 0)
    {
        python_error::raise_error(pybind11::handle(PyExc_TypeError), "property_type_mismatch", {"completion"});
    }

    return shared_ptr<pybind11::object>(new pybind11::object(move(completion)), [](pybind11::object *value)
    {
        if(Py_IsInitialized())
        {
            pybind11::gil_scoped_acquire gil;
            delete value;
        }
        else
        {
            value->release();
            delete value;
        }
    });
}

pybind11::object python_module::get_completion_error(exception_ptr error)
{
    if(!error)
    {
        return pybind11::none();
    }

    try
    {
        translate_exception(error);
    }
    catch(pybind11::error_already_set &failure)
    {
        failure.restore();
    }
    catch(const pybind11::builtin_exception &failure)
    {
        failure.set_error();
    }
    catch(const exception &failure)
    {
        auto diagnostic = python_error::get_caller_diagnostic();
        auto value = pybind11::reinterpret_borrow<pybind11::object>(PyExc_RuntimeError)(diagnostic.get_message({}, failure.what()));
        PyErr_SetObject(PyExc_RuntimeError, value.ptr());
    }
    catch(...)
    {
        auto value = python_error::create_error(pybind11::handle(PyExc_RuntimeError), string(easyvrui::get_language_key(easyvrui::error_key_t::unknown)), {});
        PyErr_SetObject(PyExc_RuntimeError, value.ptr());
    }

    PyObject *type = nullptr;
    PyObject *value = nullptr;
    PyObject *traceback = nullptr;
    PyErr_Fetch(&type, &value, &traceback);
    PyErr_NormalizeException(&type, &value, &traceback);
    Py_XDECREF(type);
    Py_XDECREF(traceback);
    return value ? pybind11::reinterpret_steal<pybind11::object>(value) : pybind11::none();
}

function<void(const easyvrui::json &)> python_module::create_completion(pybind11::object completion)
{
    if(completion.is_none())
    {
        return {};
    }

    if(PyCallable_Check(completion.ptr()) == 0)
    {
        python_error::raise_error(pybind11::handle(PyExc_TypeError), "property_type_mismatch", {"completion"});
    }

    auto retained = shared_ptr<pybind11::object>(new pybind11::object(move(completion)), [](pybind11::object *value)
    {
        if(Py_IsInitialized())
        {
            pybind11::gil_scoped_acquire gil;
            delete value;
        }
        else
        {
            value->release();
            delete value;
        }
    });

    return [retained](const easyvrui::json &response)
    {
        pybind11::gil_scoped_acquire gil;
        (*retained)(python_property_binding::convert_from_json(response));
    };
}

function<void(bool)> python_module::create_input_completion(pybind11::object completion)
{
    auto callback = create_completion(move(completion));

    if(!callback)
    {
        return {};
    }

    return [callback](bool success)
    {
        callback(easyvrui::json(success));
    };
}

void python_module::translate_exception(exception_ptr error)
{
    python_diagnostic_binding::translate_exception(error);
}

void python_module::set_application_name(const string &application_name)
{
    easyvrui::set_application_name(easyvrui::convert_str_to_u32str(application_name));
}

void python_module::run_application(const string &application_name)
{
    constexpr uint64_t SIGNAL_CHECK_INTERVAL_MILLISECOND = 100u;
    set_application_name(application_name);

    for(;;)
    {
        if(PyErr_CheckSignals() != 0)
        {
            throw pybind11::error_already_set();
        }

        bool running;
        {
            pybind11::gil_scoped_release release;
            running = easyvrui::pump(SIGNAL_CHECK_INTERVAL_MILLISECOND);
        }

        if(!running)
        {
            return;
        }
    }
}

void python_module::shutdown_application()
{
    pybind11::gil_scoped_release release;
    easyvrui::binding_support::shutdown_application();
}

void python_module::bind_module(pybind11::module_ &module)
{
    auto internal = module.def_submodule("_internal");
    primitive_binding::bind_function_list(internal);
    python_value_binding::bind_type_list(module);
    pybind11::enum_<easyvrui::tab_position_t>(module, "tab_position").value("top", easyvrui::tab_position_t::top).value("bottom", easyvrui::tab_position_t::bottom).value("left", easyvrui::tab_position_t::left).value("right", easyvrui::tab_position_t::right);
    pybind11::enum_<easyvrui::startup_position_t>(module, "startup_position").value("none", easyvrui::startup_position_t::none).value("center", easyvrui::startup_position_t::center);
    python_event_binding::bind_type_list(module);
    python_drawing_resource_binding::bind_type_list(module);
    python_render_context::bind_type(module);
    python_control_registration::bind_type_list(module);
    python_blank_binding::bind_type(module);
    python_menu_binding::bind_type_list(module);
    python_grid_binding::bind_type_list(module);
    python_listview_binding::bind_type_list(module);
    python_dialog_binding::bind_type_list(module);
    python_collection_binding::bind_type_list(module);
    python_input::bind_type_list(module);
    pybind11::class_<easyvrui::application_window_t>(module, "application_window")
    .def_readonly("id", &easyvrui::application_window_t::id)
    .def_readonly("name", &easyvrui::application_window_t::name)
    .def_readonly("title", &easyvrui::application_window_t::title)
    .def_readonly("visible", &easyvrui::application_window_t::visible);
    pybind11::class_<easyvrui::application_snapshot_t>(module, "application_snapshot")
    .def_readonly("session_id", &easyvrui::application_snapshot_t::session_id)
    .def_readonly("process_id", &easyvrui::application_snapshot_t::process_id)
    .def_readonly("name", &easyvrui::application_snapshot_t::name)
    .def_readonly("window_list", &easyvrui::application_snapshot_t::window_list)
    .def_readonly("memory_bytes", &easyvrui::application_snapshot_t::memory_bytes)
    .def_readonly("cpu_percent", &easyvrui::application_snapshot_t::cpu_percent)
    .def_readonly("gpu_percent", &easyvrui::application_snapshot_t::gpu_percent);
    module.def("get_application_snapshot_list", &easyvrui::get_application_snapshot_list);

    module.def("request_application_snapshot_list", [](pybind11::object completion)
    {
        easyvrui::request_application_snapshot_list(create_typed_completion<vector<easyvrui::application_snapshot_t>>(move(completion)));
    },
    pybind11::arg("completion"));

    module.def("request_terminate_application", [](uint64_t session_id, pybind11::object completion)
    {
        easyvrui::request_terminate_application(session_id, create_typed_completion<bool>(move(completion)));
    },
    pybind11::arg("session_id"), pybind11::arg("completion"));

    module.def("request_close_application_window", [](uint64_t session_id, uint64_t window_id, pybind11::object completion)
    {
        easyvrui::request_close_application_window(session_id, window_id, create_typed_completion<bool>(move(completion)));
    },
    pybind11::arg("session_id"), pybind11::arg("window_id"), pybind11::arg("completion"));
    module.def("terminate_application", &easyvrui::terminate_application, pybind11::arg("session_id"));
    module.def("close_application_window", &easyvrui::close_application_window, pybind11::arg("session_id"), pybind11::arg("window_id"));

    module.def("launch_application", [](const u32string &manifest_path, pybind11::object extra_argument_list)
    {
        vector<u32string> argument_list;

        if(!extra_argument_list.is_none())
        {
            for(const pybind11::handle item : extra_argument_list)
            {
                argument_list.push_back(pybind11::cast<u32string>(item));
            }
        }

        auto manifest = filesystem::path(easyvrui::convert_u32str_to_wstr(manifest_path));
        return easyvrui::launch_application(manifest, argument_list);
    },
    pybind11::arg("manifest_path"), pybind11::arg("extra_argument_list") = pybind11::none());
    constexpr double MILLISECOND_PER_SECOND = 1000.0;
    pybind11::class_<easyvrui::dialog_future, shared_ptr<easyvrui::dialog_future>>(module, "dialog_future")
    .def("is_done", &easyvrui::dialog_future::is_done)

    .def("wait_for", [](easyvrui::dialog_future &self, double timeout_second)
    {
        easyvrui::REQUIRE(isfinite(timeout_second), easyvrui::error_key_t::finite_number_required, "timeout");
        double timeout_millisecond = timeout_second * MILLISECOND_PER_SECOND;
        easyvrui::REQUIRE(isfinite(timeout_millisecond) && ((timeout_millisecond >= static_cast<double>(numeric_limits<int64_t>::min())) && (timeout_millisecond < static_cast<double>(numeric_limits<int64_t>::max()))), easyvrui::error_key_t::finite_number_required, "timeout");
        pybind11::gil_scoped_release release;
        return self.wait_for(chrono::milliseconds{static_cast<int64_t>(timeout_millisecond)});
    })

    .def("get_result", [](easyvrui::dialog_future &self)
    {
        easyvrui::json result;
        {
            pybind11::gil_scoped_release release;
            result = self.get_result();
        }

        return python_property_binding::convert_from_json(result);
    });

    internal.def("get_laser_position_offset", &easyvrui::binding_support::get_laser_position_offset);
    internal.def("set_laser_position_offset", &easyvrui::binding_support::set_laser_position_offset);
    internal.def("get_laser_rotation_offset", &easyvrui::binding_support::get_laser_rotation_offset);
    internal.def("set_laser_rotation_offset", &easyvrui::binding_support::set_laser_rotation_offset);
    internal.def("reset_body_center", &easyvrui::binding_support::reset_body_center);
    internal.def("get_input_provider_list", &easyvrui::binding_support::get_input_provider_list);
    internal.def("start_input_provider", &easyvrui::binding_support::start_input_provider);

    internal.def("select_input_provider", [](uint64_t id, pybind11::object completion, bool default_provider)
    {
        easyvrui::binding_support::select_input_provider(id, create_completion(move(completion)), default_provider);
    },
    pybind11::arg("id"), pybind11::arg("completion") = pybind11::none(), pybind11::arg("default_provider") = false);

    internal.def("record_window", [](const easyvrui::window &window)
    {
        return python_property_binding::convert_from_json(easyvrui::binding_support::record_window(window));
    });

    module.def("run", &run_application, pybind11::arg("application_name"));
    module.def("set_application_name", &set_application_name, pybind11::arg("application_name"));
    module.def("pump", &easyvrui::pump, pybind11::arg("timeout_millisecond") = uint64_t{0u});

    module.def("show_input_ui", [](easyvrui::window &item, pybind11::object rectangle, pybind11::object completion)
    {
        auto callback = create_input_completion(move(completion));
        easyvrui::rectangle_t area;

        if(pybind11::isinstance<python_rect>(rectangle))
        {
            area = rectangle.cast<const python_rect &>().get_value();
        }
        else
        {
            auto value = rectangle.cast<array<uint64_t, 4u>>();
            area = easyvrui::rectangle_t{value[0u], value[1u], value[2u], value[3u]};
        }

        easyvrui::show_input_ui(item, area, std::move(callback));
    },
    pybind11::arg("window"), pybind11::arg("rectangle"), pybind11::arg("completion") = pybind11::none());

    module.def("hide_input_ui", [](pybind11::object completion)
    {
        auto callback = create_input_completion(move(completion));
        easyvrui::hide_input_ui(std::move(callback));
    },
    pybind11::arg("completion") = pybind11::none());
    internal.def("pump_message_list", &easyvrui::binding_support::pump_message_list);
    internal.def("process_input", &easyvrui::binding_support::process_input);

    internal.def("get_input_rectangle", [](const easyvrui::control &item)
    {
        return python_rect(easyvrui::binding_support::get_input_rectangle(item));
    });

    internal.def("shutdown", &shutdown_application);
    module.def("get_application_directory", &easyvrui::get_application_directory);
    module.def("measure_text", &easyvrui::measure_text, pybind11::arg("text"), pybind11::arg("font"));
    module.def("get_preferred_ui_language", &easyvrui::get_preferred_ui_language);
    module.def("get_error_language", &easyvrui::get_error_language);

    module.def("select_error_language", [](const string &language)
    {
        easyvrui::select_error_language(language);
    });

    module.def("get_localized_error", [](const string &key, pybind11::args argument_list)
    {
        vector<string> value_list;

        for(auto argument : argument_list)
        {
            value_list.push_back(pybind11::str(argument).cast<string>());
        }

        return easyvrui::language_pack::get_current().get_message(key, value_list);
    });

    module.def("create_language_error", [](pybind11::object type, const string &key, pybind11::args argument_list)
    {
        vector<string> value_list;

        for(auto argument : argument_list)
        {
            value_list.push_back(pybind11::str(argument).cast<string>());
        }

        return python_error::create_error(type, key, value_list, python_error::get_caller_diagnostic());
    });

    python_public_value_binding::bind_type_list(module);
    python_public_control_binding::bind_type_list(module);
    pybind11::register_exception_translator(&translate_exception);
    pybind11::module_::import("atexit").attr("register")(internal.attr("shutdown"));
}

PYBIND11_MODULE(engine_interface_native, module)
{
    python_module::bind_module(module);
}