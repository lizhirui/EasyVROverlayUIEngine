#include "python_input.h"
#include "python_requirement.h"
#include "_internal/binding_support.h"
#include "python_error.h"
#include "python_event_binding.h"
#include "python_property_binding.h"
#include "easyvrui/common/error.h"
#include "easyvrui/event/event_signal.h"
#include "easyvrui/input/input_provider.h"
#include <Python.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/trampoline_self_life_support.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace py = pybind11;
using namespace std;

class python_input::provider_trampoline : public easyvrui::input_provider, public py::trampoline_self_life_support
{
    protected:
        void process_state(easyvrui::input_ui_state_t &input_ui) override
        {
            py::gil_scoped_acquire gil;
            auto callback = py::get_override(static_cast<const easyvrui::input_provider *>(this), "process_state");

            if(!callback)
            {
                easyvrui::input_provider::process_state(input_ui);
                return;
            }

            auto copy = make_shared<easyvrui::input_ui_state_t>(input_ui);
            py::object owned = py::cast(copy);
            owned.attr("_source_owner") = py::cast(static_cast<easyvrui::input_provider *>(this), py::return_value_policy::reference);

            try
            {
                callback(owned);
            }
            catch(...)
            {
                input_ui = *copy;
                throw;
            }

            input_ui = *copy;
        }

        void process_input(easyvrui::input_event_t &event) override
        {
            py::gil_scoped_acquire gil;
            auto callback = py::get_override(static_cast<const easyvrui::input_provider *>(this), "process_input");

            if(!callback)
            {
                easyvrui::input_provider::process_input(event);
                return;
            }

            auto copy = make_shared<easyvrui::input_event_t>(event);
            py::object owned = py::cast(copy);
            owned.attr("_source_owner") = py::cast(static_cast<easyvrui::input_provider *>(this), py::return_value_policy::reference);

            try
            {
                callback(owned);
            }
            catch(...)
            {
                event = *copy;
                throw;
            }

            event = *copy;
        }

        void process_drain() override
        {
            py::gil_scoped_acquire gil;
            auto callback = py::get_override(static_cast<const easyvrui::input_provider *>(this), "process_drain");

            if(callback)
            {
                callback();
            }
            else
            {
                easyvrui::input_provider::process_drain();
            }
        }

    public:
        provider_trampoline() = default;

        void process_base_state(easyvrui::input_ui_state_t &input_ui)
        {
            easyvrui::input_provider::process_state(input_ui);
        }

        void process_base_input(easyvrui::input_event_t &event)
        {
            easyvrui::input_provider::process_input(event);
        }
};

void python_input::bind_type_list(py::module_ &module)
{
    py::enum_<easyvrui::input_role_t>(module, "input_role")
    .value("layout", easyvrui::input_role_t::layout)
    .value("ime", easyvrui::input_role_t::ime);
    py::enum_<easyvrui::input_provider_state_t>(module, "input_provider_state")
    .value("stopped", easyvrui::input_provider_state_t::stopped)
    .value("starting", easyvrui::input_provider_state_t::starting)
    .value("running", easyvrui::input_provider_state_t::running);
    py::class_<easyvrui::provider_info_t>(module, "provider_info")
    .def(py::init<>())
    .def_readonly("id", &easyvrui::provider_info_t::id)
    .def_readonly("name", &easyvrui::provider_info_t::name)
    .def_readonly("language", &easyvrui::provider_info_t::language)
    .def_readonly("role", &easyvrui::provider_info_t::role)
    .def_readonly("state", &easyvrui::provider_info_t::state)
    .def_readonly("configured", &easyvrui::provider_info_t::configured)
    .def_readonly("active", &easyvrui::provider_info_t::active)
    .def_readonly("default_provider", &easyvrui::provider_info_t::default_provider)
    .def_readonly("process_id", &easyvrui::provider_info_t::process_id)
    .def_readonly("error", &easyvrui::provider_info_t::error);
    py::class_<easyvrui::input_ui_state_t, py::smart_holder>(module, "input_ui_state", py::dynamic_attr())
    .def(py::init<>())
    .def_readwrite("active", &easyvrui::input_ui_state_t::active)
    .def_readwrite("physical", &easyvrui::input_ui_state_t::physical)

    .def_property("rectangle", [](const easyvrui::input_ui_state_t &state)
    {
        return state.rectangle;
    },

    [](easyvrui::input_ui_state_t &state, const optional<easyvrui::render_rectangle_t> &value)
    {
        if(value)
        {
            PYTHON_REQUIRE((isfinite(value->left) && isfinite(value->top)) && (isfinite(value->width) && isfinite(value->height)), easyvrui::error_key_t::finite_number_required, "rectangle");
            PYTHON_REQUIRE((value->width > 0.0) && (value->height > 0.0), easyvrui::error_key_t::positive_rect_required);
        }

        state.rectangle = value;
    });

    py::enum_<easyvrui::input_event_type_t>(module, "input_event_type")
    .value("unknown", easyvrui::input_event_type_t::unknown)
    .value("key_down", easyvrui::input_event_type_t::key_down)
    .value("key_up", easyvrui::input_event_type_t::key_up)
    .value("ime_submit", easyvrui::input_event_type_t::ime_submit);
    py::class_<easyvrui::input_event_t, py::smart_holder>(module, "input_event", py::dynamic_attr())
    .def(py::init<>())
    .def_readwrite("event_type", &easyvrui::input_event_t::event_type)
    .def_property_readonly("type", &easyvrui::input_event_t::get_type)
    .def_readwrite("key", &easyvrui::input_event_t::key)
    .def_readwrite("text", &easyvrui::input_event_t::text)
    .def_readwrite("shift", &easyvrui::input_event_t::shift)
    .def_readwrite("ctrl", &easyvrui::input_event_t::ctrl)
    .def_readwrite("alt", &easyvrui::input_event_t::alt)
    .def_readwrite("meta", &easyvrui::input_event_t::meta)
    .def_readwrite("handled", &easyvrui::input_event_t::handled);
    py::class_<easyvrui::input_provider, provider_trampoline, py::smart_holder>(module, "input_provider", py::dynamic_attr())
    .def(py::init_alias<>())

    .def("process_state", [](easyvrui::input_provider &provider, easyvrui::input_ui_state_t &context)
    {
        auto *derived = dynamic_cast<provider_trampoline *>(&provider);
        PYTHON_REQUIRE(derived != nullptr, easyvrui::error_key_t::property_type_mismatch);
        derived->process_base_state(context);
    })

    .def("process_drain", [](easyvrui::input_provider &)
    {
    })

    .def("process_input", [](easyvrui::input_provider &provider, easyvrui::input_event_t &event)
    {
        auto *derived = dynamic_cast<provider_trampoline *>(&provider);
        PYTHON_REQUIRE(derived != nullptr, easyvrui::error_key_t::property_type_mismatch);
        derived->process_base_input(event);
    })

    .def("register_provider", &easyvrui::input_provider::register_provider, py::arg("role") = easyvrui::input_role_t::ime, py::arg("default_provider") = false, py::arg("name") = U"", py::arg("language") = U"en")
    .def_property_readonly("provider_list", &easyvrui::input_provider::get_provider_list, py::return_value_policy::copy)
    .def_property_readonly("role", &easyvrui::input_provider::get_role)

    .def_property_readonly("input_ui_state", [](const easyvrui::input_provider &provider)
    {
        return make_shared<easyvrui::input_ui_state_t>(provider.get_state());
    })

    .def_property_readonly("active", [](const easyvrui::input_provider &provider)
    {
        return provider.get_state().active;
    })

    .def_property_readonly("physical", [](const easyvrui::input_provider &provider)
    {
        return provider.get_state().physical;
    })

    .def("send_event", [](easyvrui::input_provider &provider, const easyvrui::input_event_t &event)
    {
        provider.send_event(event);
    },
    py::arg("event"))
    .def("commit_text", &easyvrui::input_provider::commit_text)
    .def("begin_input_task", &easyvrui::input_provider::begin_input_task)
    .def("finish_input_task", &easyvrui::input_provider::finish_input_task)
    .def_property_readonly("draining", &easyvrui::input_provider::get_draining)
    .def_property_readonly("connected", &easyvrui::input_provider::get_connected)
    .def_property_readonly("session_id", &easyvrui::input_provider::get_session_id)

    .def("run", [](easyvrui::input_provider &self)
    {
        py::gil_scoped_release release;

        easyvrui::binding_support::run_input_provider(self, []()
        {
            py::gil_scoped_acquire acquire;

            if(PyErr_CheckSignals() != 0)
            {
                throw py::error_already_set();
            }
        });
    })

    .def_property("on_state_changed", [](easyvrui::input_provider &provider)
    {
        return python_event_binding::get_signal(py::cast(&provider, py::return_value_policy::reference), "on_state_changed", py::cast(&provider.on_state_changed, py::return_value_policy::reference));
    },

    [](easyvrui::input_provider &provider, py::object value)
    {
        using signal_type = easyvrui::event_signal<easyvrui::input_provider, easyvrui::input_ui_state_t>;

        if(&value.cast<signal_type &>() != &provider.on_state_changed)
        {
            python_error::raise_error(py::handle(PyExc_AttributeError), "property_type_mismatch");
        }
    })

    .def_property("on_input", [](easyvrui::input_provider &provider)
    {
        return python_event_binding::get_signal(py::cast(&provider, py::return_value_policy::reference), "on_input", py::cast(&provider.on_input, py::return_value_policy::reference));
    },

    [](easyvrui::input_provider &provider, py::object value)
    {
        using signal_type = easyvrui::event_signal<easyvrui::input_provider, easyvrui::input_event_t>;

        if(&value.cast<signal_type &>() != &provider.on_input)
        {
            python_error::raise_error(py::handle(PyExc_AttributeError), "property_type_mismatch");
        }
    });

    auto internal = module.attr("_internal").cast<py::module_>();

    internal.def("dispatch_input_message", [](py::handle message)
    {
        return easyvrui::binding_support::dispatch_input_message(python_property_binding::convert_to_json(message));
    });
}