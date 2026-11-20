#pragma once

#include "easyvrui/control/control_base.h"
#include "easyvrui/event/event_container.h"
#include <Python.h>
#include <pybind11/pybind11.h>
#include <cstdint>
#include <memory>
#include <string>

class python_event_binding
{
    private:
        class signal_binding;

        static std::shared_ptr<PyObject> retain_object(pybind11::handle value);
        static pybind11::list get_callback_list(pybind11::object signal);
        static bool remove_callback(pybind11::object signal, pybind11::handle callback, uint64_t &token);

    public:
        static pybind11::object copy_event(easyvrui::control_input_event_args_t &event);
        static void sync_event(easyvrui::control_input_event_args_t &event, pybind11::handle copy);
        static pybind11::object get_signal(pybind11::object source, const std::string &name, pybind11::object signal);

        template <typename argument_type>
        static pybind11::object get_event(easyvrui::control_base &source, const std::string &name, easyvrui::event_container<argument_type> &event)
        {
            return get_signal(pybind11::cast(&source, pybind11::return_value_policy::reference), name, pybind11::cast(&event, pybind11::return_value_policy::reference));
        }

        static void bind_type_list(pybind11::module_ &module);
};