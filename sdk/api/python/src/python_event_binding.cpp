#include "python_event_binding.h"
#include "python_error.h"
#include "python_property_binding.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/control/property.h"
#include "easyvrui/event/event_signal.h"
#include "easyvrui/input/input_provider.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <memory>
#include <string>
#include <type_traits>
#include <variant>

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

py::object python_event_binding::copy_event(easyvrui::event_data_t &event)
{
    py::object owned = py::cast(make_shared<easyvrui::event_data_t>(event));
    owned.attr("_source_owner") = py::cast(&event.source, py::return_value_policy::reference);
    return owned;
}

void python_event_binding::sync_event(easyvrui::event_data_t &event, py::handle copy)
{
    const auto &owned = py::cast<const easyvrui::event_data_t &>(copy);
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

py::object python_event_binding::get_event(easyvrui::control_base &source, const string &name, easyvrui::event_container<easyvrui::event_data_t &> &event)
{
    return get_signal(py::cast(&source, py::return_value_policy::reference), name, py::cast(&event, py::return_value_policy::reference));
}

class python_event_binding::signal_binding
{
    private:
        static size_t get_argument_count(py::handle handler)
        {
            py::object signature;

            try
            {
                auto target = py::reinterpret_borrow<py::object>(handler);

                if(((!PyFunction_Check(handler.ptr())) && (!PyMethod_Check(handler.ptr()))) && (!PyCFunction_Check(handler.ptr())))
                {
                    auto call = py::getattr(handler, "__call__", py::none());

                    if(PyMethod_Check(call.ptr()) || PyFunction_Check(call.ptr()))
                    {
                        target = std::move(call);
                    }
                }

                signature = py::module_::import("inspect").attr("signature")(target);
            }
            catch(const py::error_already_set &error)
            {
                if(!error.matches(PyExc_TypeError) && !error.matches(PyExc_ValueError))
                {
                    throw;
                }

                python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch", {"callback"});
            }

            try
            {
                signature.attr("bind")(py::none(), py::none());
                return 2u;
            }
            catch(const py::error_already_set &error)
            {
                if(!error.matches(PyExc_TypeError))
                {
                    throw;
                }
            }

            try
            {
                signature.attr("bind")(py::none());
                return 1u;
            }
            catch(const py::error_already_set &error)
            {
                if(!error.matches(PyExc_TypeError))
                {
                    throw;
                }

                python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch", {"callback"});
            }
        }

        template <typename source_type>
        static py::object get_source_object(source_type &source)
        {
            if constexpr(is_same_v<source_type, easyvrui::control_base>)
            {
                if(auto retained = source.weak_from_this().lock())
                {
                    return py::cast(retained);
                }
            }

            return py::cast(&source, py::return_value_policy::reference);
        }

        template <typename source_type, typename payload_type>
        class handler_callback
        {
            private:
                std::shared_ptr<PyObject> weak_signal;
                std::shared_ptr<uint64_t> token;
                size_t argument_count;
                std::shared_ptr<PyObject> retained_handler;

                py::object get_handler() const
                {
                    if(retained_handler)
                    {
                        return py::reinterpret_borrow<py::object>(retained_handler.get());
                    }

                    py::object self = py::reinterpret_borrow<py::object>(weak_signal.get())();

                    if(self.is_none())
                    {
                        return py::none();
                    }

                    for(auto item : get_callback_list(self))
                    {
                        auto entry = py::reinterpret_borrow<py::tuple>(item);

                        if(entry[0u].template cast<uint64_t>() == (*token))
                        {
                            return py::reinterpret_borrow<py::object>(entry[1u]);
                        }
                    }

                    return py::none();
                }

            public:
                handler_callback(std::shared_ptr<PyObject> weak_signal, std::shared_ptr<uint64_t> token, size_t argument_count) : weak_signal(std::move(weak_signal)), token(std::move(token)), argument_count(argument_count)
                {
                }

                handler_callback(handler_callback &&) = default;

                handler_callback(const handler_callback &other) : weak_signal(other.weak_signal), token(other.token), argument_count(other.argument_count), retained_handler(other.retained_handler)
                {
                    if((!retained_handler) && Py_IsInitialized())
                    {
                        py::gil_scoped_acquire gil;
                        auto handler = other.get_handler();

                        if(!handler.is_none())
                        {
                            retained_handler = retain_object(handler);
                        }
                    }
                }

                void operator()(source_type &source, payload_type &payload) const
                {
                    if(!Py_IsInitialized())
                    {
                        return;
                    }

                    py::gil_scoped_acquire gil;
                    auto handler = get_handler();

                    if(handler.is_none())
                    {
                        return;
                    }

                    if constexpr(is_same_v<remove_reference_t<payload_type>, easyvrui::event_data_t>)
                    {
                        py::object owned = copy_event(payload);

                        try
                        {
                            if(argument_count == 2u)
                            {
                                handler(get_source_object(source), owned);
                            }
                            else
                            {
                                handler(owned);
                            }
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
                        auto copy = make_shared<remove_reference_t<payload_type>>(payload);
                        py::object owned = py::cast(copy);
                        owned.attr("_source_owner") = get_source_object(source);

                        try
                        {
                            if(argument_count == 2u)
                            {
                                handler(get_source_object(source), owned);
                            }
                            else
                            {
                                handler(owned);
                            }
                        }
                        catch(...)
                        {
                            payload = *copy;
                            throw;
                        }

                        payload = *copy;
                    }
                }
        };

        template <typename source_type, typename payload_type>
        static uint64_t add_callback(py::object event_object, py::function handler)
        {
            using signal_type = easyvrui::event_signal<source_type, payload_type>;
            const size_t ARGUMENT_COUNT = get_argument_count(handler);
            auto weak_signal = retain_object(py::weakref(event_object));
            auto token = make_shared<uint64_t>(0u);
            auto &signal = event_object.cast<signal_type &>();
            auto callback = handler_callback<source_type, payload_type>(std::move(weak_signal), token, ARGUMENT_COUNT);
            *token = signal.add(std::move(callback));

            try
            {
                get_callback_list(event_object).append(py::make_tuple(*token, handler, ARGUMENT_COUNT));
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
            using signal_type = easyvrui::event_signal<source_type, payload_type>;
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
            using signal_type = easyvrui::event_signal<source_type, payload_type>;
            py::class_<signal_type, py::smart_holder>(module, name, py::dynamic_attr())
            .def(py::init<>())
            .def("call", &signal_type::call, py::arg("source"), py::arg("payload"))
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
            bind_signal<easyvrui::control_base, easyvrui::event_data_t &>(module, "event_container");
            bind_signal<easyvrui::input_provider, easyvrui::input_ui_state_t>(module, "input_ui_state_event");
            bind_signal<easyvrui::input_provider, easyvrui::input_event_t>(module, "input_event_signal");
        }
};

void python_event_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvrui::property_container, py::smart_holder>(module, "property_container")

    .def(py::init([](py::object value_list)
    {
        easyvrui::property_container result;

        if(value_list.is_none())
        {
            return result;
        }

        if(py::isinstance<easyvrui::property_container>(value_list))
        {
            return value_list.cast<easyvrui::property_container>();
        }

        for(auto item : py::dict(value_list))
        {
            result.insert(py::cast<u32string>(item.first), python_property_binding::decode_value(item.second));
        }

        return result;
    }),
    py::arg("value_list") = py::none())

    .def("insert", [](easyvrui::property_container &value_list, u32string key, py::handle value)
    {
        value_list.insert(move(key), python_property_binding::decode_value(value));
    },
    py::arg("key"), py::arg("value"))

    .def("remove", [](easyvrui::property_container &value_list, const u32string &key)
    {
        return value_list.remove(key);
    },
    py::arg("key"))
    .def("__len__", &easyvrui::property_container::get_size)

    .def("__contains__", [](const easyvrui::property_container &value_list, const u32string &key)
    {
        return value_list.contains(key);
    })

    .def("__getitem__", [](const easyvrui::property_container &value_list, const u32string &key)
    {
        if(!value_list.contains(key))
        {
            python_error::raise_error(py::handle(PyExc_KeyError), "unknown_property", {easyvrui::convert_u32str_to_str(key)});
        }

        return python_property_binding::encode_value(value_list.get_value(key));
    })

    .def("__setitem__", [](easyvrui::property_container &value_list, const u32string &key, py::handle value)
    {
        auto decoded = python_property_binding::decode_value(value);
        value_list.remove(key);
        value_list.insert(key, decoded);
    })

    .def("__delitem__", [](easyvrui::property_container &value_list, const u32string &key)
    {
        if(!value_list.remove(key))
        {
            python_error::raise_error(py::handle(PyExc_KeyError), "unknown_property", {easyvrui::convert_u32str_to_str(key)});
        }
    })

    .def("get_property", [](const easyvrui::property_container &value_list, const u32string &key, py::handle expected_type)
    {
        if(!value_list.contains(key))
        {
            python_error::raise_error(py::handle(PyExc_KeyError), "unknown_property", {easyvrui::convert_u32str_to_str(key)});
        }

        auto value = value_list.get_value(key);
        auto encoded = python_property_binding::encode_value(value);
        bool matched = false;

        if(PyType_Check(expected_type.ptr()) != 0)
        {
            matched = py::type::of(encoded).is(expected_type);
        }
        else
        {
            auto origin = py::getattr(expected_type, "__origin__", py::none());
            auto argument_list = py::getattr(expected_type, "__args__", py::tuple());
            bool container = py::isinstance<py::list>(encoded) || py::isinstance<py::set>(encoded);

            if((container && origin.is(py::type::of(encoded))) && py::isinstance<py::tuple>(argument_list))
            {
                auto argument = argument_list.cast<py::tuple>();

                if(argument.size() == 1u)
                {
                    matched = visit([&argument](const auto &item)
                    {
                        using value_type = remove_cvref_t<decltype(item)>;

                        if constexpr(requires{typename value_type::value_type;})
                        {
                            using element_type = typename value_type::value_type;
                            return py::type::of(py::cast(element_type{})).is(argument[0u]);
                        }
                        else
                        {
                            return false;
                        }
                    },
                    value);
                }
            }
        }

        if(!matched)
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch", {easyvrui::convert_u32str_to_str(key)});
        }

        return encoded;
    },
    py::arg("key"), py::arg("expected_type"))

    .def("get", [](const easyvrui::property_container &value_list, const u32string &key, py::object fallback)
    {
        return value_list.contains(key) ? python_property_binding::encode_value(value_list.get_value(key)) : fallback;
    },
    py::arg("key"), py::arg("default") = py::none())

    .def("get_key_list", [](const easyvrui::property_container &value_list)
    {
        py::list key_list;

        for(const auto &entry : value_list.get_item_list())
        {
            key_list.append(py::cast(entry.first));
        }

        return key_list;
    })

    .def("get_value_list", [](const easyvrui::property_container &value_list)
    {
        py::list result;

        for(const auto &entry : value_list.get_item_list())
        {
            result.append(python_property_binding::encode_value(entry.second));
        }

        return result;
    })

    .def("get_item_list", [](const easyvrui::property_container &value_list)
    {
        py::list result;

        for(const auto &[key, value] : value_list.get_item_list())
        {
            result.append(py::make_tuple(py::cast(key), python_property_binding::encode_value(value)));
        }

        return result;
    })

    .def("__iter__", [](const easyvrui::property_container &value_list)
    {
        py::list key_list;

        for(const auto &entry : value_list.get_item_list())
        {
            key_list.append(py::cast(entry.first));
        }

        return key_list.attr("__iter__")();
    })

    .def("clear", [](easyvrui::property_container &value_list)
    {
        value_list = easyvrui::property_container{};
    })

    .def("update", [](easyvrui::property_container &value_list, py::object incoming)
    {
        py::object mapping = py::isinstance<easyvrui::property_container>(incoming) ? incoming.attr("get_item_list")() : incoming;
        easyvrui::property_container result = value_list;

        for(auto item : py::dict(mapping))
        {
            auto key = py::cast<u32string>(item.first);
            auto value = python_property_binding::decode_value(item.second);
            result.remove(key);
            result.insert(key, value);
        }

        value_list = result;
    });

    py::class_<easyvrui::event_data_t, py::smart_holder>(module, "event_data", py::dynamic_attr())

    .def(py::init([](easyvrui::control_base &source, py::object data, const u32string &name)
    {
        easyvrui::property_container value;

        if(!data.is_none())
        {
            value = py::isinstance<easyvrui::property_container>(data) ? data.cast<easyvrui::property_container>() : py::cast<easyvrui::property_container>(py::type::of<easyvrui::property_container>()(data));
        }

        return make_shared<easyvrui::event_data_t>(easyvrui::event_data_t{source, std::move(value), name});
    }),
    py::arg("source"), py::arg("data") = py::none(), py::arg("name") = U"", py::keep_alive<1, 2>())
    .def_readwrite("name", &easyvrui::event_data_t::name)
    .def_property_readonly("source", [](py::object self) -> py::object
    {
        auto &event = self.cast<easyvrui::event_data_t &>();

        if(auto retained = event.source.weak_from_this().lock())
        {
            return py::cast(retained);
        }

        return py::cast(&event.source, py::return_value_policy::reference_internal, self);
    })

    .def_property("data", [](easyvrui::event_data_t &event) -> easyvrui::property_container &
    {
        return event.data;
    },

    [](easyvrui::event_data_t &event, py::object value_list)
    {
        event.data = py::isinstance<easyvrui::property_container>(value_list) ? value_list.cast<easyvrui::property_container>() : py::cast<easyvrui::property_container>(py::type::of<easyvrui::property_container>()(value_list));
    },
    py::return_value_policy::reference_internal);
    signal_binding::bind_type_list(module);
}