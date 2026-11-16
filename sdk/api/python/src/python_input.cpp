#include "python_input.h"
#include "_internal/binding_support.h"
#include "python_error.h"
#include "python_event_binding.h"
#include "python_property_binding.h"
#include "easyvrui/common/error.h"
#include "easyvrui/control/property.h"
#include "easyvrui/event/event_signal.h"
#include "easyvrui/input/input_provider.h"
#include <Python.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/trampoline_self_life_support.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <array>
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
    .def_property("rectangle", [](const easyvrui::input_ui_state_t &state) -> py::object
    {
        if(!state.rectangle)
        {
            return py::none();
        }

        const auto &rectangle = *state.rectangle;
        return py::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    },

    [](easyvrui::input_ui_state_t &state, py::object value)
    {
        if(value.is_none())
        {
            state.rectangle.reset();
            return;
        }

        auto coordinate_list = value.cast<py::sequence>();
        array<double, 4u> rectangle{};
        easyvrui::REQUIRE(static_cast<size_t>(py::len(coordinate_list)) == rectangle.size(), easyvrui::error_key_t::property_type_mismatch);

        for(size_t index = 0u;index < rectangle.size();index++)
        {
            auto coordinate = coordinate_list[static_cast<py::ssize_t>(index)];
            easyvrui::REQUIRE((py::isinstance<py::int_>(coordinate) || py::isinstance<py::float_>(coordinate)) && !py::isinstance<py::bool_>(coordinate), easyvrui::error_key_t::property_type_mismatch);
            rectangle[index] = coordinate.cast<double>();
            easyvrui::REQUIRE(isfinite(rectangle[index]), easyvrui::error_key_t::finite_number_required, "rectangle");
        }

        easyvrui::REQUIRE((rectangle[2u] > 0.0) && (rectangle[3u] > 0.0), easyvrui::error_key_t::positive_rect_required);
        state.rectangle = easyvrui::render_rectangle_t{rectangle[0u], rectangle[1u], rectangle[2u], rectangle[3u]};
    });

    py::enum_<easyvrui::input_event_type_t>(module, "input_event_type")
    .value("unknown", easyvrui::input_event_type_t::unknown)
    .value("key_down", easyvrui::input_event_type_t::key_down)
    .value("key_up", easyvrui::input_event_type_t::key_up)
    .value("ime_submit", easyvrui::input_event_type_t::ime_submit);
    py::class_<easyvrui::input_event_t, py::smart_holder>(module, "input_event", py::dynamic_attr())
    .def(py::init<>())
    .def_readwrite("event_type", &easyvrui::input_event_t::event_type)
    .def("get_type", &easyvrui::input_event_t::get_type)
    .def_property_readonly("type", &easyvrui::input_event_t::get_type)
    .def_readwrite("key", &easyvrui::input_event_t::key)
    .def_readwrite("text", &easyvrui::input_event_t::text)
    .def_readwrite("shift", &easyvrui::input_event_t::shift)
    .def_readwrite("ctrl", &easyvrui::input_event_t::ctrl)
    .def_readwrite("alt", &easyvrui::input_event_t::alt)
    .def_readwrite("meta", &easyvrui::input_event_t::meta)
    .def_readwrite("handled", &easyvrui::input_event_t::handled)
    .def_property("data", [](easyvrui::input_event_t &event) -> easyvrui::property_container &
    {
        return event.data;
    },

    [](easyvrui::input_event_t &event, py::object value_list)
    {
        event.data = py::isinstance<easyvrui::property_container>(value_list) ? value_list.cast<easyvrui::property_container>() : py::cast<easyvrui::property_container>(py::type::of<easyvrui::property_container>()(value_list));
    },
    py::return_value_policy::reference_internal);
    py::class_<easyvrui::input_provider, provider_trampoline, py::smart_holder>(module, "input_provider", py::dynamic_attr())
    .def(py::init_alias<>())

    .def("process_state", [](easyvrui::input_provider &provider, easyvrui::input_ui_state_t &context)
    {
        auto *derived = dynamic_cast<provider_trampoline *>(&provider);
        easyvrui::REQUIRE(derived != nullptr, easyvrui::error_key_t::property_type_mismatch);
        derived->process_base_state(context);
    })

    .def("process_drain", [](easyvrui::input_provider &)
    {
    })

    .def("process_input", [](easyvrui::input_provider &provider, easyvrui::input_event_t &event)
    {
        auto *derived = dynamic_cast<provider_trampoline *>(&provider);
        easyvrui::REQUIRE(derived != nullptr, easyvrui::error_key_t::property_type_mismatch);
        derived->process_base_input(event);
    })

    .def("register_provider", &easyvrui::input_provider::register_provider, py::arg("role") = easyvrui::input_role_t::ime, py::arg("default_provider") = false, py::arg("name") = U"", py::arg("language") = U"en")
    .def("get_provider_list", &easyvrui::input_provider::get_provider_list, py::return_value_policy::copy)
    .def_property_readonly("provider_list", &easyvrui::input_provider::get_provider_list, py::return_value_policy::copy)
    .def("get_role", &easyvrui::input_provider::get_role)
    .def_property_readonly("role", &easyvrui::input_provider::get_role)

    .def("get_state", [](const easyvrui::input_provider &provider)
    {
        return make_shared<easyvrui::input_ui_state_t>(provider.get_state());
    })

    .def_property_readonly("state", [](const easyvrui::input_provider &provider)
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

    .def("send_event", [](easyvrui::input_provider &provider, py::object event)
    {
        if(py::isinstance<easyvrui::input_event_t>(event))
        {
            provider.send_event(event.cast<const easyvrui::input_event_t &>());
        }
        else
        {
            easyvrui::binding_support::send_input_event(provider, python_property_binding::convert_to_json(event));
        }
    })

    .def("commit_text", &easyvrui::input_provider::commit_text)
    .def("begin_input_task", &easyvrui::input_provider::begin_input_task)
    .def("finish_input_task", &easyvrui::input_provider::finish_input_task)
    .def("get_draining", &easyvrui::input_provider::get_draining)

    .def("send_key", [](easyvrui::input_provider &provider, const u32string &key, bool down, bool shift, bool ctrl, bool alt, bool meta)
    {
        easyvrui::input_event_t event;
        event.event_type = down ? "key_down" : "key_up";
        event.key = key;
        event.shift = shift;
        event.ctrl = ctrl;
        event.alt = alt;
        event.meta = meta;
        provider.send_event(event);
    },
    py::arg("key"), py::arg("down") = true, py::arg("shift") = false, py::arg("ctrl") = false, py::arg("alt") = false, py::arg("meta") = false)
    .def("run", &easyvrui::input_provider::run, py::call_guard<py::gil_scoped_release>())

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