#include "python_event_binding.h"
#include "python_error.h"
#include "_internal/binding_support.h"
#include "easyvrui/control/listview_column.h"
#include "easyvrui/control/listview_item.h"
#include "easyvrui/control/menuitem.h"
#include "easyvrui/control/tabpage.h"
#include "easyvrui/control/tree_node.h"
#include "easyvrui/event/event_signal.h"
#include "easyvrui/input/input_provider.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <cstddef>
#include <utility>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <variant>

namespace py = pybind11;
using namespace std;

static py::object get_event_item(const py::object &event)
{
    if(py::hasattr(event, "_item_owner"))
    {
        return event.attr("_item_owner");
    }

    return py::hasattr(event, "_resolve_item") ? event.attr("_resolve_item")() : py::none();
}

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
    bool numeric = py::isinstance<py::int_>(callback);

    if(numeric)
    {
        token = py::cast<uint64_t>(callback);
    }
    else
    {
        py::tuple snapshot(get_callback_list(signal));
        bool found = false;

        for(auto item : snapshot)
        {
            auto entry = py::reinterpret_borrow<py::tuple>(item);
            int32_t comparison = PyObject_RichCompareBool(entry[1u].ptr(), callback.ptr(), Py_EQ);

            if(comparison < 0)
            {
                throw py::error_already_set();
            }

            if(comparison == 1)
            {
                found = true;
                token = entry[0u].cast<uint64_t>();
                break;
            }
        }

        if(!found)
        {
            return false;
        }
    }

    auto callback_list = get_callback_list(signal);

    for(py::ssize_t index = 0;index < static_cast<py::ssize_t>(callback_list.size());index++)
    {
        auto entry = py::reinterpret_borrow<py::tuple>(callback_list[index]);

        if(entry[0u].cast<uint64_t>() == token)
        {
            if(PySequence_DelItem(callback_list.ptr(), index) != 0)
            {
                throw py::error_already_set();
            }

            return true;
        }
    }

    return numeric;
}

py::object python_event_binding::copy_event(easyvrui::control_input_event_args_t &event)
{
    return py::cast(make_shared<easyvrui::control_input_event_args_t>(event));
}

void python_event_binding::sync_event(easyvrui::control_input_event_args_t &event, py::handle copy)
{
    event = py::cast<const easyvrui::control_input_event_args_t &>(copy);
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

class python_event_binding::signal_binding
{
    private:
        static void validate_callback(py::handle handler)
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
                handler_callback(std::shared_ptr<PyObject> weak_signal, std::shared_ptr<uint64_t> token) : weak_signal(std::move(weak_signal)), token(std::move(token))
                {
                }

                handler_callback(handler_callback &&) = default;

                handler_callback(const handler_callback &other) : weak_signal(other.weak_signal), token(other.token), retained_handler(other.retained_handler)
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

                    auto copy = make_shared<payload_type>(payload);
                    auto sender = get_source_object(source);
                    py::object owned = py::cast(copy);

                    if constexpr(is_same_v<source_type, easyvrui::control_base>)
                    {
                        if(!source.weak_from_this().expired())
                        {
                            owned.attr("_source_owner") = sender;
                        }
                    }
                    else
                    {
                        owned.attr("_source_owner") = sender;
                    }

                    if constexpr(is_same_v<payload_type, easyvrui::control_collection_event_args_t> || is_same_v<payload_type, easyvrui::menu_item_event_args_t>)
                    {
                        if(payload.item)
                        {
                            if(auto owner = payload.item->weak_from_this().lock())
                            {
                                owned.attr("_item_owner") = py::cast(owner);
                            }
                            else
                            {
                                auto lifetime = easyvrui::binding_support::get_control_dispatch_token(*payload.item);
                                owned.attr("_resolve_item") = py::cpp_function([item = payload.item, lifetime, thread_id = this_thread::get_id()]() -> py::object
                                {
                                    return ((this_thread::get_id() == thread_id) && !lifetime.expired()) ? py::cast(item, py::return_value_policy::reference) : py::none();
                                });
                            }
                        }
                    }
                    else if constexpr(is_same_v<payload_type, easyvrui::tabpage_event_args_t>)
                    {
                        if(payload.page)
                        {
                            if(auto owner = payload.page->weak_from_this().lock())
                            {
                                owned.attr("_item_owner") = py::cast(owner);
                            }
                        }
                    }
                    else if constexpr(is_same_v<payload_type, easyvrui::tree_node_event_args_t>)
                    {
                        if(payload.node)
                        {
                            if(auto owner = payload.node->weak_from_this().lock())
                            {
                                owned.attr("_item_owner") = py::cast(owner);
                            }
                        }
                    }

                    try
                    {
                        handler(sender, owned);
                    }
                    catch(...)
                    {
                        payload = *copy;
                        throw;
                    }

                    payload = *copy;
                }
        };

        template <typename source_type, typename payload_type>
        static uint64_t add_callback(py::object event_object, py::function handler)
        {
            using signal_type = easyvrui::event_signal<source_type, payload_type>;
            validate_callback(handler);
            auto weak_signal = retain_object(py::weakref(event_object));
            auto token = make_shared<uint64_t>(0u);
            auto &signal = event_object.cast<signal_type &>();
            auto callback = handler_callback<source_type, payload_type>(std::move(weak_signal), token);
            *token = signal.add(std::move(callback), true);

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
            .def("call", &signal_type::call, py::arg("sender"), py::arg("data"))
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

            .def("__len__", &signal_type::get_size)
            .def("__call__", &signal_type::call, py::arg("sender"), py::arg("data"))

            .def("__bool__", [](const signal_type &signal)
            {
                return !signal.is_empty();
            });
        }

    public:
        static void bind_type_list(py::module_ &module)
        {
            bind_signal<easyvrui::control_base, easyvrui::event_args_t>(module, "event_container");
            bind_signal<easyvrui::control_base, easyvrui::cancel_event_args_t>(module, "_cancel_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::key_event_args_t>(module, "_key_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::text_input_event_args_t>(module, "_text_input_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::pointer_event_args_t>(module, "_pointer_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::scroll_event_args_t>(module, "_scroll_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::interaction_end_event_args_t>(module, "_interaction_end_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::property_changed_event_args_t>(module, "_property_changed_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::control_collection_event_args_t>(module, "_control_collection_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::menu_item_event_args_t>(module, "_menu_item_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::tabpage_event_args_t>(module, "_tabpage_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::listview_column_event_args_t>(module, "_listview_column_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::listview_item_event_args_t>(module, "_listview_item_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::grid_column_event_args_t>(module, "_grid_column_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::grid_cell_event_args_t>(module, "_grid_cell_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::tree_node_event_args_t>(module, "_tree_node_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::render_error_event_args_t>(module, "_render_error_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::controller_event_args_t>(module, "_controller_event_args_signal");
            bind_signal<easyvrui::control_base, easyvrui::global_pointer_event_args_t>(module, "_global_pointer_event_args_signal");
            bind_signal<easyvrui::input_provider, easyvrui::input_ui_state_t>(module, "input_ui_state_event");
            bind_signal<easyvrui::input_provider, easyvrui::input_event_t>(module, "input_event_signal");
        }
};

void python_event_binding::bind_type_list(py::module_ &module)
{
    py::enum_<easyvrui::control_input_type_t>(module, "control_input_type")
    .value("none", easyvrui::control_input_type_t::none)
    .value("click", easyvrui::control_input_type_t::click)
    .value("focus_in", easyvrui::control_input_type_t::focus_in)
    .value("focus_out", easyvrui::control_input_type_t::focus_out)
    .value("pointer_enter", easyvrui::control_input_type_t::pointer_enter)
    .value("pointer_leave", easyvrui::control_input_type_t::pointer_leave)
    .value("pointer_move", easyvrui::control_input_type_t::pointer_move)
    .value("pointer_down", easyvrui::control_input_type_t::pointer_down)
    .value("pointer_up", easyvrui::control_input_type_t::pointer_up)
    .value("scroll", easyvrui::control_input_type_t::scroll)
    .value("key_down", easyvrui::control_input_type_t::key_down)
    .value("key_up", easyvrui::control_input_type_t::key_up)
    .value("text_input", easyvrui::control_input_type_t::text_input)
    .value("controller_input", easyvrui::control_input_type_t::controller_input);
    py::class_<easyvrui::event_args_t, shared_ptr<easyvrui::event_args_t>>(module, "event_args", py::dynamic_attr()).def(py::init<>());
    py::class_<easyvrui::global_pointer_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::global_pointer_event_args_t>>(module, "global_pointer_event_args_t", py::dynamic_attr()).def(py::init<>()).def_readwrite("hand", &easyvrui::global_pointer_event_args_t::hand).def_readwrite("button", &easyvrui::global_pointer_event_args_t::button).def_readwrite("timestamp_ms", &easyvrui::global_pointer_event_args_t::timestamp_ms);
    py::class_<easyvrui::cancel_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::cancel_event_args_t>>(module, "cancel_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("cancel", &easyvrui::cancel_event_args_t::cancel);
    py::class_<easyvrui::key_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::key_event_args_t>>(module, "key_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("key", &easyvrui::key_event_args_t::key).def_readwrite("shift", &easyvrui::key_event_args_t::shift).def_readwrite("ctrl", &easyvrui::key_event_args_t::ctrl).def_readwrite("alt", &easyvrui::key_event_args_t::alt).def_readwrite("meta", &easyvrui::key_event_args_t::meta).def_readwrite("handled", &easyvrui::key_event_args_t::handled);
    py::class_<easyvrui::text_input_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::text_input_event_args_t>>(module, "text_input_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("text", &easyvrui::text_input_event_args_t::text).def_readwrite("handled", &easyvrui::text_input_event_args_t::handled);
    py::class_<easyvrui::pointer_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::pointer_event_args_t>>(module, "pointer_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("hand", &easyvrui::pointer_event_args_t::hand).def_readwrite("left", &easyvrui::pointer_event_args_t::left).def_readwrite("top", &easyvrui::pointer_event_args_t::top).def_readwrite("x", &easyvrui::pointer_event_args_t::x).def_readwrite("y", &easyvrui::pointer_event_args_t::y).def_readwrite("captured", &easyvrui::pointer_event_args_t::captured).def_readwrite("cancelled", &easyvrui::pointer_event_args_t::cancelled).def_readwrite("handled", &easyvrui::pointer_event_args_t::handled).def_readwrite("has_position", &easyvrui::pointer_event_args_t::has_position).def_readwrite("has_local_position", &easyvrui::pointer_event_args_t::has_local_position).def_readwrite("shift", &easyvrui::pointer_event_args_t::shift).def_readwrite("ctrl", &easyvrui::pointer_event_args_t::ctrl).def_readwrite("alt", &easyvrui::pointer_event_args_t::alt).def_readwrite("meta", &easyvrui::pointer_event_args_t::meta);
    py::class_<easyvrui::scroll_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::scroll_event_args_t>>(module, "scroll_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("hand", &easyvrui::scroll_event_args_t::hand).def_readwrite("delta_x", &easyvrui::scroll_event_args_t::delta_x).def_readwrite("delta_y", &easyvrui::scroll_event_args_t::delta_y).def_readwrite("handled", &easyvrui::scroll_event_args_t::handled);
    py::class_<easyvrui::interaction_end_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::interaction_end_event_args_t>>(module, "interaction_end_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("cancelled", &easyvrui::interaction_end_event_args_t::cancelled);
    py::class_<easyvrui::property_changed_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::property_changed_event_args_t>>(module, "property_changed_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("property_name", &easyvrui::property_changed_event_args_t::property_name);
    py::class_<easyvrui::control_collection_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::control_collection_event_args_t>>(module, "control_collection_event_args", py::dynamic_attr()).def(py::init<>()).def_property_readonly("item", &get_event_item).def_readwrite("index", &easyvrui::control_collection_event_args_t::index);
    py::class_<easyvrui::menu_item_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::menu_item_event_args_t>>(module, "menu_item_event_args", py::dynamic_attr()).def(py::init<>()).def_property_readonly("item", &get_event_item).def_readwrite("index", &easyvrui::menu_item_event_args_t::index);
    py::class_<easyvrui::tabpage_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::tabpage_event_args_t>>(module, "tabpage_event_args", py::dynamic_attr()).def(py::init<>()).def_readonly("page", &easyvrui::tabpage_event_args_t::page).def_readwrite("index", &easyvrui::tabpage_event_args_t::index);
    py::class_<easyvrui::listview_column_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::listview_column_event_args_t>>(module, "listview_column_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("column", &easyvrui::listview_column_event_args_t::column).def_readwrite("index", &easyvrui::listview_column_event_args_t::index);
    py::class_<easyvrui::listview_item_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::listview_item_event_args_t>>(module, "listview_item_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("item", &easyvrui::listview_item_event_args_t::item).def_readwrite("index", &easyvrui::listview_item_event_args_t::index);
    py::class_<easyvrui::grid_column_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::grid_column_event_args_t>>(module, "grid_column_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("index", &easyvrui::grid_column_event_args_t::index).def_readwrite("width", &easyvrui::grid_column_event_args_t::width);
    py::class_<easyvrui::grid_cell_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::grid_cell_event_args_t>>(module, "grid_cell_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("row", &easyvrui::grid_cell_event_args_t::row).def_readwrite("column", &easyvrui::grid_cell_event_args_t::column).def_readwrite("error", &easyvrui::grid_cell_event_args_t::error);
    py::class_<easyvrui::tree_node_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::tree_node_event_args_t>>(module, "tree_node_event_args", py::dynamic_attr()).def(py::init<>()).def_readonly("node", &easyvrui::tree_node_event_args_t::node);
    py::class_<easyvrui::render_error_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::render_error_event_args_t>>(module, "render_error_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("message", &easyvrui::render_error_event_args_t::message);
    py::class_<easyvrui::controller_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::controller_event_args_t>>(module, "controller_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("hand", &easyvrui::controller_event_args_t::hand).def_readwrite("trigger", &easyvrui::controller_event_args_t::trigger).def_readwrite("grip", &easyvrui::controller_event_args_t::grip).def_readwrite("joystick_x", &easyvrui::controller_event_args_t::joystick_x).def_readwrite("joystick_y", &easyvrui::controller_event_args_t::joystick_y).def_readwrite("joystick_pressed", &easyvrui::controller_event_args_t::joystick_pressed).def_readwrite("primary", &easyvrui::controller_event_args_t::primary).def_readwrite("secondary", &easyvrui::controller_event_args_t::secondary);
    py::class_<easyvrui::control_input_event_args_t, easyvrui::event_args_t, shared_ptr<easyvrui::control_input_event_args_t>>(module, "control_input_event_args", py::dynamic_attr()).def(py::init<>()).def_readwrite("type", &easyvrui::control_input_event_args_t::type).def_readwrite("hand", &easyvrui::control_input_event_args_t::hand).def_readwrite("key", &easyvrui::control_input_event_args_t::key).def_readwrite("text", &easyvrui::control_input_event_args_t::text).def_readwrite("left", &easyvrui::control_input_event_args_t::left).def_readwrite("top", &easyvrui::control_input_event_args_t::top).def_readwrite("x", &easyvrui::control_input_event_args_t::x).def_readwrite("y", &easyvrui::control_input_event_args_t::y).def_readwrite("steps", &easyvrui::control_input_event_args_t::steps).def_readwrite("horizontal", &easyvrui::control_input_event_args_t::horizontal).def_readwrite("shift", &easyvrui::control_input_event_args_t::shift).def_readwrite("ctrl", &easyvrui::control_input_event_args_t::ctrl).def_readwrite("alt", &easyvrui::control_input_event_args_t::alt).def_readwrite("meta", &easyvrui::control_input_event_args_t::meta).def_readwrite("captured", &easyvrui::control_input_event_args_t::captured).def_readwrite("cancelled", &easyvrui::control_input_event_args_t::cancelled).def_readwrite("handled", &easyvrui::control_input_event_args_t::handled).def_readwrite("has_position", &easyvrui::control_input_event_args_t::has_position).def_readwrite("has_local_position", &easyvrui::control_input_event_args_t::has_local_position);
    signal_binding::bind_type_list(module);
}