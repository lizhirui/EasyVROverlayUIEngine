#include "python_module.h"
#include "primitive_binding.h"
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
#include "easyvr/application.h"
#include "easyvr/application_catalog.h"
#include "easyvr/client/connection.h"
#include "easyvr/client/dialog_future.h"
#include "easyvr/common/error.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/tabcontrol.h"
#include "easyvr/control/window.h"
#include "easyvr/core/ui_runtime.h"
#include "easyvr/engine_configuration.h"
#include "easyvr/localization/error.h"
#include "easyvr/localization/language_pack.h"
#include "easyvr/localization/request_error.h"
#include "easyvr/render/command_renderer.h"
#include <Python.h>
#include <pybind11/stl.h>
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

function<void(const easyvr::json &)> python_module::create_completion(pybind11::object completion)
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

    return [retained](const easyvr::json &response)
    {
        pybind11::gil_scoped_acquire gil;
        (*retained)(python_property_binding::convert_from_json(response));
    };
}

void python_module::translate_exception(exception_ptr error)
{
    try
    {
        rethrow_exception(error);
    }
    catch(const easyvr::engine_error &failure)
    {
        auto value = python_error::create_error(pybind11::handle(PyExc_RuntimeError), string(easyvr::get_language_key(failure.get_key())), failure.get_argument_list(), failure);
        PyErr_SetObject(PyExc_RuntimeError, value.ptr());
    }
    catch(const easyvr::request_error &failure)
    {
        auto value = python_error::create_error(pybind11::handle(PyExc_RuntimeError), failure.get_language_key(), failure.get_argument_list(), failure);
        PyErr_SetObject(PyExc_RuntimeError, value.ptr());
    }
    catch(const easyvr::localized_invalid_argument &failure)
    {
        auto value = python_error::create_error(pybind11::handle(PyExc_ValueError), string(easyvr::get_language_key(failure.get_language_key())), failure.get_argument_list(), failure);
        PyErr_SetObject(PyExc_ValueError, value.ptr());
    }
    catch(const easyvr::localized_runtime_error &failure)
    {
        auto value = python_error::create_error(pybind11::handle(PyExc_RuntimeError), string(easyvr::get_language_key(failure.get_language_key())), failure.get_argument_list(), failure);
        PyErr_SetObject(PyExc_RuntimeError, value.ptr());
    }
}

void python_module::set_session_name(const string &session_name)
{
    easyvr::ui_runtime::get_current().set_session_name(easyvr::convert_str_to_u32str(session_name));
}

void python_module::run_application(const string &session_name)
{
    constexpr auto SIGNAL_CHECK_INTERVAL = chrono::milliseconds(100);
    auto &runtime = easyvr::ui_runtime::get_current();
    set_session_name(session_name);

    while(runtime.get_has_window() && (!runtime.stopped))
    {
        if(PyErr_CheckSignals() != 0)
        {
            throw pybind11::error_already_set();
        }

        pybind11::gil_scoped_release release;
        easyvr::pump();

        if(runtime.get_has_window() && (!runtime.stopped))
        {
            runtime.wait_for_activity(chrono::steady_clock::now() + SIGNAL_CHECK_INTERVAL);
        }
    }
}

void python_module::shutdown_application()
{
    auto &runtime = easyvr::ui_runtime::get_current();

    try
    {
        runtime.shutdown();
    }
    catch(...)
    {
    }

    pybind11::gil_scoped_release release;
    runtime.get_connection().close();
}

void python_module::bind_module(pybind11::module_ &module)
{
    primitive_binding::bind_function_list(module);
    python_value_binding::bind_type_list(module);
    pybind11::enum_<easyvr::tab_position_t>(module, "tab_position").value("top", easyvr::tab_position_t::top).value("bottom", easyvr::tab_position_t::bottom).value("left", easyvr::tab_position_t::left).value("right", easyvr::tab_position_t::right);
    pybind11::enum_<easyvr::startup_position_t>(module, "startup_position").value("none", easyvr::startup_position_t::none).value("center", easyvr::startup_position_t::center);
    python_event_binding::bind_type_list(module);
    python_drawing_resource_binding::bind_type_list(module);
    python_render_context::bind_type(module);
    python_control_registration::bind_type_list(module);
    python_menu_binding::bind_type_list(module);
    python_grid_binding::bind_type_list(module);
    python_listview_binding::bind_type_list(module);
    python_dialog_binding::bind_type_list(module);
    python_collection_binding::bind_type_list(module);
    python_input::bind_type_list(module);
    pybind11::class_<easyvr::application_window_t>(module, "application_window")
    .def_readonly("id", &easyvr::application_window_t::id)
    .def_readonly("name", &easyvr::application_window_t::name)
    .def_readonly("title", &easyvr::application_window_t::title)
    .def_readonly("visible", &easyvr::application_window_t::visible);
    pybind11::class_<easyvr::application_snapshot_t>(module, "application_snapshot")
    .def_readonly("session_id", &easyvr::application_snapshot_t::session_id)
    .def_readonly("process_id", &easyvr::application_snapshot_t::process_id)
    .def_readonly("name", &easyvr::application_snapshot_t::name)
    .def_readonly("window_list", &easyvr::application_snapshot_t::window_list)
    .def_readonly("memory_bytes", &easyvr::application_snapshot_t::memory_bytes)
    .def_readonly("cpu_percent", &easyvr::application_snapshot_t::cpu_percent)
    .def_readonly("gpu_percent", &easyvr::application_snapshot_t::gpu_percent);
    module.def("get_application_snapshot_list", &easyvr::get_application_snapshot_list);
    module.def("terminate_application", &easyvr::terminate_application, pybind11::arg("session_id"));
    module.def("close_application_window", &easyvr::close_application_window, pybind11::arg("session_id"), pybind11::arg("window_id"));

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

        auto manifest = filesystem::path(easyvr::convert_u32str_to_wstr(manifest_path));
        return easyvr::launch_application(manifest, argument_list);
    },
    pybind11::arg("manifest_path"), pybind11::arg("extra_argument_list") = pybind11::none());
    module.attr("event_hook") = module.attr("event_container");
    module.attr("event_source") = module.attr("control_base");
    module.attr("control_item_collection") = module.attr("item_collection");
    module.attr("render_context") = module.attr("drawing_context");
    constexpr double MILLISECOND_PER_SECOND = 1000.0;
    pybind11::class_<easyvr::dialog_future, shared_ptr<easyvr::dialog_future>>(module, "dialog_future")
    .def("is_done", &easyvr::dialog_future::is_done)

    .def("wait_for", [](easyvr::dialog_future &self, double timeout_second)
    {
        easyvr::REQUIRE(isfinite(timeout_second), easyvr::error_key_t::finite_number_required, "timeout");
        double timeout_millisecond = timeout_second * MILLISECOND_PER_SECOND;
        easyvr::REQUIRE(isfinite(timeout_millisecond) && ((timeout_millisecond >= static_cast<double>(numeric_limits<int64_t>::min())) && (timeout_millisecond < static_cast<double>(numeric_limits<int64_t>::max()))), easyvr::error_key_t::finite_number_required, "timeout");
        pybind11::gil_scoped_release release;
        return self.wait_for(chrono::milliseconds{static_cast<int64_t>(timeout_millisecond)});
    })

    .def("get_result", [](easyvr::dialog_future &self)
    {
        easyvr::json result;
        {
            pybind11::gil_scoped_release release;
            result = self.get_result();
        }

        return python_property_binding::convert_from_json(result);
    });

    pybind11::class_<easyvr::engine_configuration>(module, "engine_configuration")
    .def(pybind11::init<>())
    .def_property("laser_position_offset", &easyvr::engine_configuration::get_laser_position_offset, &easyvr::engine_configuration::set_laser_position_offset)
    .def_property("laser_rotation_offset", &easyvr::engine_configuration::get_laser_rotation_offset, &easyvr::engine_configuration::set_laser_rotation_offset)
    .def("reset_body_center", &easyvr::engine_configuration::reset_body_center)
    .def("get_input_provider_list", &easyvr::engine_configuration::get_input_provider_list)
    .def("start_input_provider", &easyvr::engine_configuration::start_input_provider, pybind11::arg("id"))

    .def("select_input_provider", [](easyvr::engine_configuration &self, uint64_t id, pybind11::object completion, bool default_provider)
    {
        self.select_input_provider(id, create_completion(move(completion)), default_provider);
    },
    pybind11::arg("id"), pybind11::arg("completion") = pybind11::none(), pybind11::arg("default_provider") = false);
    module.attr("configuration") = pybind11::cast(&easyvr::engine_configuration::get_current(), pybind11::return_value_policy::reference);

    module.def("record_window", [](const easyvr::window &window)
    {
        easyvr::command_renderer renderer(easyvr::ui_runtime::get_current(), window, false);
        pybind11::list result;

        for(const auto &node : renderer.get_node_list())
        {
            pybind11::dict value;
            value["node"] = node.id;
            value["command_list"] = python_property_binding::convert_from_json(node.command_list);
            result.append(value);
        }

        return result;
    });

    module.def("run", &run_application, pybind11::arg("session_name"));
    module.def("set_session_name", &set_session_name, pybind11::arg("session_name"));
    module.def("pump", &easyvr::pump);

    module.def("show_input_ui", [](easyvr::window &item, pybind11::object rectangle, pybind11::object completion)
    {
        auto callback = create_completion(move(completion));
        easyvr::rectangle_t area;

        if(pybind11::isinstance<python_rect>(rectangle))
        {
            area = rectangle.cast<const python_rect &>().get_value();
        }
        else
        {
            auto value = rectangle.cast<array<uint64_t, 4u>>();
            area = easyvr::rectangle_t{value[0u], value[1u], value[2u], value[3u]};
        }

        easyvr::show_input_ui(item, area, std::move(callback));
    },
    pybind11::arg("window"), pybind11::arg("rectangle"), pybind11::arg("completion") = pybind11::none());

    module.def("hide_input_ui", [](pybind11::object completion)
    {
        auto callback = create_completion(move(completion));
        easyvr::hide_input_ui(std::move(callback));
    },
    pybind11::arg("completion") = pybind11::none());
    module.def("shutdown", &shutdown_application);
    module.def("get_error_language", &easyvr::get_error_language);

    module.def("select_error_language", [](const string &language)
    {
        easyvr::select_error_language(language);
    });

    module.def("get_localized_error", [](const string &key, pybind11::args argument_list)
    {
        vector<string> value_list;

        for(auto argument : argument_list)
        {
            value_list.push_back(pybind11::str(argument).cast<string>());
        }

        return easyvr::language_pack::get_current().get_message(key, value_list);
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

    pybind11::register_exception_translator(&translate_exception);
    pybind11::module_::import("atexit").attr("register")(module.attr("shutdown"));
}

PYBIND11_MODULE(engine_interface_native, module)
{
    python_module::bind_module(module);
}