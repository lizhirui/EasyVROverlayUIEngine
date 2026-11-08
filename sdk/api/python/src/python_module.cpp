#include "python_module.h"
#include "primitive_binding.h"
#include "python_collection_binding.h"
#include "python_control_registration.h"
#include "python_drawing_resource_binding.h"
#include "python_error.h"
#include "python_event_binding.h"
#include "python_input.h"
#include "python_property_binding.h"
#include "python_rect.h"
#include "python_render_context.h"
#include "python_value_binding.h"
#include "easyvr/application.h"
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
#include <pybind11/stl.h>
#include <array>
#include <chrono>
#include <exception>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

using namespace std;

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

void python_module::run_application()
{
    constexpr auto SIGNAL_CHECK_INTERVAL = chrono::milliseconds(100);
    auto &runtime = easyvr::ui_runtime::get_current();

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
    python_event_binding::bind_type_list(module);
    python_drawing_resource_binding::bind_type_list(module);
    python_render_context::bind_type(module);
    python_control_registration::bind_type_list(module);
    python_collection_binding::bind_type_list(module);
    python_input::bind_type_list(module);
    module.attr("event_hook") = module.attr("event_container");
    module.attr("event_source") = module.attr("control_base");
    module.attr("control_item_collection") = module.attr("item_collection");
    module.attr("render_context") = module.attr("drawing_context");
    pybind11::class_<easyvr::dialog_future, shared_ptr<easyvr::dialog_future>>(module, "dialog_future")
    .def("is_done", &easyvr::dialog_future::is_done)

    .def("wait_for", [](easyvr::dialog_future &self, double timeout_second)
    {
        return self.wait_for(chrono::duration_cast<chrono::milliseconds>(chrono::duration<double>(timeout_second)));
    })

    .def("get_result", [](easyvr::dialog_future &self)
    {
        return python_property_binding::convert_from_json(self.get_result());
    });

    pybind11::class_<easyvr::engine_configuration>(module, "engine_configuration")
    .def(pybind11::init<>())
    .def_property("laser_position_offset", &easyvr::engine_configuration::get_laser_position_offset, &easyvr::engine_configuration::set_laser_position_offset)
    .def_property("laser_rotation_offset", &easyvr::engine_configuration::get_laser_rotation_offset, &easyvr::engine_configuration::set_laser_rotation_offset)
    .def("reset_body_center", &easyvr::engine_configuration::reset_body_center)
    .def("get_input_provider_list", &easyvr::engine_configuration::get_input_provider_list)
    .def("start_input_provider", &easyvr::engine_configuration::start_input_provider, pybind11::arg("id"))

    .def("select_input_provider", [](easyvr::engine_configuration &self, uint64_t id, pybind11::object completion)
    {
        self.select_input_provider(id, completion.is_none() ? std::function<void(const easyvr::json &)>{} : std::function<void(const easyvr::json &)>([completion](const easyvr::json &response)
        {
            pybind11::gil_scoped_acquire gil;
            completion(python_property_binding::convert_from_json(response));
        }));
    },
    pybind11::arg("id"), pybind11::arg("completion") = pybind11::none());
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

    module.def("run", &run_application);
    module.def("pump", &easyvr::pump);

    module.def("show_input_ui", [](easyvr::window &item, pybind11::object rectangle, pybind11::object completion)
    {
        auto callback = completion.is_none() ? std::function<void(const easyvr::json &)>{} : std::function<void(const easyvr::json &)>([completion](const easyvr::json &response)
        {
            pybind11::gil_scoped_acquire gil;
            completion(python_property_binding::convert_from_json(response));
        });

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
        auto callback = completion.is_none() ? std::function<void(const easyvr::json &)>{} : std::function<void(const easyvr::json &)>([completion](const easyvr::json &response)
        {
            pybind11::gil_scoped_acquire gil;
            completion(python_property_binding::convert_from_json(response));
        });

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