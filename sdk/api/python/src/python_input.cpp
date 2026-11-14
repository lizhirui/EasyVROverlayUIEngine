#include "python_input.h"
#include "python_error.h"
#include "python_event_binding.h"
#include "python_property_binding.h"
#include "easyvr/common/error.h"
#include "easyvr/control/property.h"
#include "easyvr/event/event_signal.h"
#include "easyvr/input/input_provider.h"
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

class python_input::provider_trampoline : public easyvr::input_provider, public py::trampoline_self_life_support
{
    protected:
        void process_state(easyvr::input_ui_state_t &input_ui) override
        {
            py::gil_scoped_acquire gil;
            auto callback = py::get_override(static_cast<const easyvr::input_provider *>(this), "process_state");

            if(!callback)
            {
                easyvr::input_provider::process_state(input_ui);
                return;
            }

            auto copy = make_shared<easyvr::input_ui_state_t>(input_ui);
            py::object owned = py::cast(copy);
            owned.attr("_source_owner") = py::cast(static_cast<easyvr::input_provider *>(this), py::return_value_policy::reference);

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

        void process_input(easyvr::input_event_t &event) override
        {
            py::gil_scoped_acquire gil;
            auto callback = py::get_override(static_cast<const easyvr::input_provider *>(this), "process_input");

            if(!callback)
            {
                easyvr::input_provider::process_input(event);
                return;
            }

            auto copy = make_shared<easyvr::input_event_t>(event);
            py::object owned = py::cast(copy);
            owned.attr("_source_owner") = py::cast(static_cast<easyvr::input_provider *>(this), py::return_value_policy::reference);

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
            auto callback = py::get_override(static_cast<const easyvr::input_provider *>(this), "process_drain");

            if(callback)
            {
                callback();
            }
            else
            {
                easyvr::input_provider::process_drain();
            }
        }

    public:
        provider_trampoline() = default;

        void process_base_state(easyvr::input_ui_state_t &input_ui)
        {
            easyvr::input_provider::process_state(input_ui);
        }

        void process_base_input(easyvr::input_event_t &event)
        {
            easyvr::input_provider::process_input(event);
        }
};

void python_input::bind_type_list(py::module_ &module)
{
    py::enum_<easyvr::input_role_t>(module, "input_role")
    .value("layout", easyvr::input_role_t::layout)
    .value("ime", easyvr::input_role_t::ime);
    py::enum_<easyvr::input_provider_state_t>(module, "input_provider_state")
    .value("stopped", easyvr::input_provider_state_t::stopped)
    .value("starting", easyvr::input_provider_state_t::starting)
    .value("running", easyvr::input_provider_state_t::running);
    py::class_<easyvr::provider_info_t>(module, "provider_info")
    .def(py::init<>())
    .def_readonly("id", &easyvr::provider_info_t::id)
    .def_readonly("name", &easyvr::provider_info_t::name)
    .def_readonly("language", &easyvr::provider_info_t::language)
    .def_readonly("role", &easyvr::provider_info_t::role)
    .def_readonly("state", &easyvr::provider_info_t::state)
    .def_readonly("configured", &easyvr::provider_info_t::configured)
    .def_readonly("active", &easyvr::provider_info_t::active)
    .def_readonly("default_provider", &easyvr::provider_info_t::default_provider)
    .def_readonly("process_id", &easyvr::provider_info_t::process_id)
    .def_readonly("error", &easyvr::provider_info_t::error);
    py::class_<easyvr::input_ui_state_t, py::smart_holder>(module, "input_ui_state", py::dynamic_attr())
    .def(py::init<>())
    .def_readwrite("active", &easyvr::input_ui_state_t::active)
    .def_readwrite("physical", &easyvr::input_ui_state_t::physical)
    .def_property("rectangle", [](const easyvr::input_ui_state_t &state) -> py::object
    {
        if(!state.rectangle)
        {
            return py::none();
        }

        const auto &rectangle = *state.rectangle;
        return py::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    },

    [](easyvr::input_ui_state_t &state, py::object value)
    {
        if(value.is_none())
        {
            state.rectangle.reset();
            return;
        }

        auto coordinate_list = value.cast<py::sequence>();
        array<double, 4u> rectangle{};
        easyvr::REQUIRE(static_cast<size_t>(py::len(coordinate_list)) == rectangle.size(), easyvr::error_key_t::property_type_mismatch);

        for(size_t index = 0u;index < rectangle.size();index++)
        {
            auto coordinate = coordinate_list[static_cast<py::ssize_t>(index)];
            easyvr::REQUIRE((py::isinstance<py::int_>(coordinate) || py::isinstance<py::float_>(coordinate)) && !py::isinstance<py::bool_>(coordinate), easyvr::error_key_t::property_type_mismatch);
            rectangle[index] = coordinate.cast<double>();
            easyvr::REQUIRE(isfinite(rectangle[index]), easyvr::error_key_t::finite_number_required, "rectangle");
        }

        easyvr::REQUIRE((rectangle[2u] > 0.0) && (rectangle[3u] > 0.0), easyvr::error_key_t::positive_rect_required);
        state.rectangle = easyvr::render_rectangle_t{rectangle[0u], rectangle[1u], rectangle[2u], rectangle[3u]};
    });

    py::class_<easyvr::input_event_t, py::smart_holder>(module, "input_event", py::dynamic_attr())
    .def(py::init<>())
    .def_readwrite("event_type", &easyvr::input_event_t::event_type)
    .def_readwrite("key", &easyvr::input_event_t::key)
    .def_readwrite("text", &easyvr::input_event_t::text)
    .def_readwrite("shift", &easyvr::input_event_t::shift)
    .def_readwrite("ctrl", &easyvr::input_event_t::ctrl)
    .def_readwrite("alt", &easyvr::input_event_t::alt)
    .def_readwrite("meta", &easyvr::input_event_t::meta)
    .def_readwrite("handled", &easyvr::input_event_t::handled)
    .def_property("data", [](easyvr::input_event_t &event) -> easyvr::property_container &
    {
        return event.data;
    },

    [](easyvr::input_event_t &event, py::object value_list)
    {
        event.data = py::isinstance<easyvr::property_container>(value_list) ? value_list.cast<easyvr::property_container>() : py::cast<easyvr::property_container>(py::type::of<easyvr::property_container>()(value_list));
    },
    py::return_value_policy::reference_internal);
    py::class_<easyvr::input_provider, provider_trampoline, py::smart_holder>(module, "input_provider", py::dynamic_attr())
    .def(py::init_alias<>())

    .def("process_state", [](easyvr::input_provider &provider, easyvr::input_ui_state_t &context)
    {
        auto *derived = dynamic_cast<provider_trampoline *>(&provider);
        easyvr::REQUIRE(derived != nullptr, easyvr::error_key_t::property_type_mismatch);
        derived->process_base_state(context);
    })

    .def("process_drain", [](easyvr::input_provider &)
    {
    })

    .def("process_input", [](easyvr::input_provider &provider, easyvr::input_event_t &event)
    {
        auto *derived = dynamic_cast<provider_trampoline *>(&provider);
        easyvr::REQUIRE(derived != nullptr, easyvr::error_key_t::property_type_mismatch);
        derived->process_base_input(event);
    })

    .def("register_provider", &easyvr::input_provider::register_provider, py::arg("role") = easyvr::input_role_t::ime, py::arg("default_provider") = false, py::arg("name") = U"", py::arg("language") = U"en")
    .def("get_provider_list", &easyvr::input_provider::get_provider_list, py::return_value_policy::copy)
    .def_property_readonly("provider_list", &easyvr::input_provider::get_provider_list, py::return_value_policy::copy)
    .def("get_role", &easyvr::input_provider::get_role)
    .def_property_readonly("role", &easyvr::input_provider::get_role)

    .def("get_state", [](const easyvr::input_provider &provider)
    {
        return make_shared<easyvr::input_ui_state_t>(provider.get_state());
    })

    .def_property_readonly("state", [](const easyvr::input_provider &provider)
    {
        return make_shared<easyvr::input_ui_state_t>(provider.get_state());
    })

    .def_property_readonly("active", [](const easyvr::input_provider &provider)
    {
        return provider.get_state().active;
    })

    .def_property_readonly("physical", [](const easyvr::input_provider &provider)
    {
        return provider.get_state().physical;
    })

    .def("send_event", [](easyvr::input_provider &provider, py::object event)
    {
        if(py::isinstance<easyvr::input_event_t>(event))
        {
            provider.send_event(event.cast<const easyvr::input_event_t &>());
        }
        else
        {
            provider.send_event(python_property_binding::convert_to_json(event));
        }
    })

    .def("commit_text", &easyvr::input_provider::commit_text)
    .def("begin_input_task", &easyvr::input_provider::begin_input_task)
    .def("finish_input_task", &easyvr::input_provider::finish_input_task)
    .def("get_draining", &easyvr::input_provider::get_draining)

    .def("send_key", [](easyvr::input_provider &provider, const u32string &key, bool down, bool shift, bool ctrl, bool alt, bool meta)
    {
        easyvr::input_event_t event;
        event.event_type = down ? "key_down" : "key_up";
        event.key = key;
        event.shift = shift;
        event.ctrl = ctrl;
        event.alt = alt;
        event.meta = meta;
        provider.send_event(event);
    },
    py::arg("key"), py::arg("down") = true, py::arg("shift") = false, py::arg("ctrl") = false, py::arg("alt") = false, py::arg("meta") = false)
    .def("run", &easyvr::input_provider::run, py::call_guard<py::gil_scoped_release>())

    .def_static("dispatch_message", [](py::handle message)
    {
        return easyvr::input_provider::dispatch_message(python_property_binding::convert_to_json(message));
    })

    .def_property("on_state_changed", [](easyvr::input_provider &provider)
    {
        return python_event_binding::get_signal(py::cast(&provider, py::return_value_policy::reference), "on_state_changed", py::cast(&provider.on_state_changed, py::return_value_policy::reference));
    },

    [](easyvr::input_provider &provider, py::object value)
    {
        using signal_type = easyvr::event_signal<easyvr::input_provider, easyvr::input_ui_state_t>;

        if(&value.cast<signal_type &>() != &provider.on_state_changed)
        {
            python_error::raise_error(py::handle(PyExc_AttributeError), "property_type_mismatch");
        }
    })

    .def_property("on_input", [](easyvr::input_provider &provider)
    {
        return python_event_binding::get_signal(py::cast(&provider, py::return_value_policy::reference), "on_input", py::cast(&provider.on_input, py::return_value_policy::reference));
    },

    [](easyvr::input_provider &provider, py::object value)
    {
        using signal_type = easyvr::event_signal<easyvr::input_provider, easyvr::input_event_t>;

        if(&value.cast<signal_type &>() != &provider.on_input)
        {
            python_error::raise_error(py::handle(PyExc_AttributeError), "property_type_mismatch");
        }
    });
}