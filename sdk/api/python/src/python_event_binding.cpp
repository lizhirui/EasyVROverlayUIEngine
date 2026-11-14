#include "python_event_binding.h"
#include "python_error.h"
#include "python_property_binding.h"
#include "easyvr/common/text_encoding.h"
#include "easyvr/control/property.h"
#include "easyvr/event/event_signal.h"
#include "easyvr/input/input_provider.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>

namespace py = pybind11;
using namespace std;

shared_ptr<PyObject> python_event_binding::retain_object(py::handle value)
{
    Py_INCREF(value.ptr());

    return shared_ptr<PyObject>(value.ptr(), [](PyObject *object)
    {
        if(Py_IsInitialized())
        {
            py::gil_scoped_acquire gil;
            Py_DECREF(object);
        }
    });
}

py::list python_event_binding::get_callback_list(py::object signal)
{
    if(!py::hasattr(signal, "_callback_list"))
    {
        signal.attr("_callback_list") = py::list();
    }

    return signal.attr("_callback_list").cast<py::list>();
}

bool python_event_binding::remove_callback(py::object signal, py::handle callback, uint64_t &token)
{
    auto callback_list = get_callback_list(signal);
    py::list remaining;
    bool found = false;
    bool numeric = py::isinstance<py::int_>(callback);

    if(numeric)
    {
        token = py::cast<uint64_t>(callback);
    }

    for(auto item : callback_list)
    {
        auto entry = py::reinterpret_borrow<py::tuple>(item);
        bool is_match = numeric ? (entry[0u].cast<uint64_t>() == token) : (entry[1u].ptr() == callback.ptr());

        if((!numeric) && (!is_match))
        {
            int32_t comparison = PyObject_RichCompareBool(entry[1u].ptr(), callback.ptr(), Py_EQ);

            if(comparison < 0)
            {
                throw py::error_already_set();
            }

            is_match = comparison == 1;
        }

        if((!found) && is_match)
        {
            found = true;
            token = entry[0u].cast<uint64_t>();
        }
        else
        {
            remaining.append(entry);
        }
    }

    signal.attr("_callback_list") = remaining;
    return found || numeric;
}

py::object python_event_binding::copy_event(easyvr::event_data_t &event)
{
    py::object owned = py::cast(make_shared<easyvr::event_data_t>(event));
    owned.attr("_source_owner") = py::cast(&event.source, py::return_value_policy::reference);
    return owned;
}

void python_event_binding::sync_event(easyvr::event_data_t &event, py::handle copy)
{
    const auto &owned = py::cast<const easyvr::event_data_t &>(copy);
    event.data = owned.data;
    event.name = owned.name;
}

py::object python_event_binding::get_signal(py::object source, const string &name, py::object signal)
{
    if(!py::hasattr(source, "_native_signal_cache"))
    {
        source.attr("_native_signal_cache") = py::dict();
    }

    auto signal_map = source.attr("_native_signal_cache").cast<py::dict>();
    py::str key(name);

    if(signal_map.contains(key))
    {
        return signal_map[key];
    }

    signal.attr("_source_owner") = source;
    signal_map[key] = signal;
    return signal;
}

py::object python_event_binding::get_event(easyvr::control_base &source, const string &name, easyvr::event_container<easyvr::event_data_t &> &event)
{
    return get_signal(py::cast(&source, py::return_value_policy::reference), name, py::cast(&event, py::return_value_policy::reference));
}

class python_event_binding::signal_binding
{
    private:
        template <typename source_type, typename payload_type>
        static uint64_t add_callback(py::object event_object, py::function handler)
        {
            using signal_type = easyvr::event_signal<source_type, payload_type>;
            using value_type = remove_reference_t<payload_type>;
            auto weak_signal = retain_object(py::weakref(event_object));
            auto token = make_shared<uint64_t>(0u);
            auto &signal = event_object.cast<signal_type &>();

            *token = signal.add([weak_signal, token](source_type &source, payload_type &payload)
            {
                py::gil_scoped_acquire gil;
                py::object self = py::reinterpret_borrow<py::object>(weak_signal.get())();

                if(self.is_none())
                {
                    return;
                }

                py::object resolved_handler = py::none();

                for(auto item : get_callback_list(self))
                {
                    auto entry = py::reinterpret_borrow<py::tuple>(item);

                    if(entry[0u].cast<uint64_t>() == (*token))
                    {
                        resolved_handler = entry[1u];
                        break;
                    }
                }

                if(resolved_handler.is_none())
                {
                    return;
                }

                if constexpr(is_same_v<value_type, easyvr::event_data_t>)
                {
                    static_cast<void>(source);
                    py::object owned = copy_event(payload);

                    try
                    {
                        resolved_handler(owned);
                    }
                    catch(...)
                    {
                        sync_event(payload, owned);
                        throw;
                    }

                    sync_event(payload, owned);
                }
                else
                {
                    auto copy = make_shared<value_type>(payload);
                    py::object owned = py::cast(copy);
                    owned.attr("_source_owner") = py::cast(&source, py::return_value_policy::reference);

                    try
                    {
                        resolved_handler(owned);
                    }
                    catch(...)
                    {
                        payload = *copy;
                        throw;
                    }

                    payload = *copy;
                }
            });

            try
            {
                get_callback_list(event_object).append(py::make_tuple(*token, handler));
            }
            catch(...)
            {
                signal.remove(*token);
                throw;
            }

            return *token;
        }

        template <typename source_type, typename payload_type>
        static bool remove_handler(py::object self, py::handle callback)
        {
            using signal_type = easyvr::event_signal<source_type, payload_type>;
            uint64_t token = 0u;

            if(!remove_callback(self, callback, token))
            {
                return false;
            }

            return self.cast<signal_type &>().remove(token);
        }

        template <typename source_type, typename payload_type>
        static void bind_signal(py::module_ &module, const char *name)
        {
            using signal_type = easyvr::event_signal<source_type, payload_type>;
            py::class_<signal_type, py::smart_holder>(module, name, py::dynamic_attr())
            .def("add", &add_callback<source_type, payload_type>, py::arg("callback"))
            .def("remove", &remove_handler<source_type, payload_type>, py::arg("callback_or_token"))

            .def("__iadd__", [](py::object self, py::function callback)
            {
                add_callback<source_type, payload_type>(self, callback);
                return self;
            },
            py::is_operator())

            .def("__isub__", [](py::object self, py::object callback)
            {
                remove_handler<source_type, payload_type>(self, callback);
                return self;
            },
            py::is_operator())

            .def("clear", [](py::object self)
            {
                self.cast<signal_type &>().clear();
                self.attr("_callback_list") = py::list();
            })

            .def("is_empty", &signal_type::is_empty)

            .def("__bool__", [](const signal_type &signal)
            {
                return !signal.is_empty();
            });
        }

    public:
        static void bind_type_list(py::module_ &module)
        {
            bind_signal<easyvr::control_base, easyvr::event_data_t &>(module, "event_container");
            bind_signal<easyvr::input_provider, easyvr::input_ui_state_t>(module, "input_ui_state_event");
            bind_signal<easyvr::input_provider, easyvr::input_event_t>(module, "input_event_signal");
        }
};

void python_event_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvr::property_container, py::smart_holder>(module, "property_container")

    .def(py::init([](py::object value_list)
    {
        easyvr::property_container result;

        if(value_list.is_none())
        {
            return result;
        }

        if(py::isinstance<easyvr::property_container>(value_list))
        {
            return value_list.cast<easyvr::property_container>();
        }

        for(auto item : py::dict(value_list))
        {
            result.insert(py::cast<u32string>(item.first), python_property_binding::decode_value(item.second));
        }

        return result;
    }),
    py::arg("value_list") = py::none())
    .def("__len__", &easyvr::property_container::get_size)

    .def("__contains__", [](const easyvr::property_container &value_list, const u32string &key)
    {
        return value_list.contains(key);
    })

    .def("__getitem__", [](const easyvr::property_container &value_list, const u32string &key)
    {
        if(!value_list.contains(key))
        {
            python_error::raise_error(py::handle(PyExc_KeyError), "unknown_property", {easyvr::convert_u32str_to_str(key)});
        }

        return python_property_binding::encode_value(value_list.get_value(key));
    })

    .def("__setitem__", [](easyvr::property_container &value_list, const u32string &key, py::handle value)
    {
        auto decoded = python_property_binding::decode_value(value);
        value_list.remove(key);
        value_list.insert(key, decoded);
    })

    .def("__delitem__", [](easyvr::property_container &value_list, const u32string &key)
    {
        if(!value_list.remove(key))
        {
            python_error::raise_error(py::handle(PyExc_KeyError), "unknown_property", {easyvr::convert_u32str_to_str(key)});
        }
    })

    .def("get_property", [](const easyvr::property_container &value_list, const u32string &key, py::object fallback)
    {
        return value_list.contains(key) ? python_property_binding::encode_value(value_list.get_value(key)) : fallback;
    },
    py::arg("key"), py::arg("default") = py::none())

    .def("get_key_list", [](const easyvr::property_container &value_list)
    {
        py::list key_list;

        for(const auto &entry : value_list.get_item_list())
        {
            key_list.append(py::cast(entry.first));
        }

        return key_list;
    })

    .def("get_value_list", [](const easyvr::property_container &value_list)
    {
        py::list result;

        for(const auto &entry : value_list.get_item_list())
        {
            result.append(python_property_binding::encode_value(entry.second));
        }

        return result;
    })

    .def("get_item_list", [](const easyvr::property_container &value_list)
    {
        py::list result;

        for(const auto &[key, value] : value_list.get_item_list())
        {
            result.append(py::make_tuple(py::cast(key), python_property_binding::encode_value(value)));
        }

        return result;
    })

    .def("__iter__", [](const easyvr::property_container &value_list)
    {
        py::list key_list;

        for(const auto &entry : value_list.get_item_list())
        {
            key_list.append(py::cast(entry.first));
        }

        return key_list.attr("__iter__")();
    })

    .def("clear", [](easyvr::property_container &value_list)
    {
        value_list = easyvr::property_container{};
    })

    .def("update", [](easyvr::property_container &value_list, py::object incoming)
    {
        py::object mapping = py::isinstance<easyvr::property_container>(incoming) ? incoming.attr("get_item_list")() : incoming;
        easyvr::property_container result = value_list;

        for(auto item : py::dict(mapping))
        {
            auto key = py::cast<u32string>(item.first);
            auto value = python_property_binding::decode_value(item.second);
            result.remove(key);
            result.insert(key, value);
        }

        value_list = result;
    });

    py::class_<easyvr::event_data_t, py::smart_holder>(module, "event_data", py::dynamic_attr())
    .def_readwrite("name", &easyvr::event_data_t::name)
    .def_property_readonly("source", [](py::object self) -> py::object
    {
        return self.attr("_source_owner");
    })

    .def_property("data", [](easyvr::event_data_t &event) -> easyvr::property_container &
    {
        return event.data;
    },

    [](easyvr::event_data_t &event, py::object value_list)
    {
        event.data = py::isinstance<easyvr::property_container>(value_list) ? value_list.cast<easyvr::property_container>() : py::cast<easyvr::property_container>(py::type::of<easyvr::property_container>()(value_list));
    },
    py::return_value_policy::reference_internal);
    signal_binding::bind_type_list(module);
}