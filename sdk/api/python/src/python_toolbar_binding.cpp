#include "python_toolbar_binding.h"
#include "python_collection_binding.h"
#include "python_toolbar_trampoline.h"
#include "python_toolbar_button_trampoline.h"
#include "python_control_binding.h"
#include "python_control_trampoline.h"
#include "python_container_trampoline.h"
#include "python_error.h"
#include "drawing_image.h"
#include "easyvrui/control/button.h"
#include "easyvrui/control/toolbar.h"
#include "easyvrui/control/toolbar_button.h"
#include "easyvrui/control/toolbar_button_collection.h"
#include <pybind11/stl.h>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <string>

namespace py = pybind11;
using namespace std;

void python_toolbar_binding::bind_type_list(py::module_ &module)
{
    using button_type = easyvrui::toolbar_button;
    using collection_type = easyvrui::toolbar_button_collection;
    py::class_<button_type, easyvrui::button, python_toolbar_button_trampoline<button_type>, py::smart_holder> button(module, "toolbar_button", py::dynamic_attr());
    button.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<button_type>(button);
    python_control_binding::bind_toolbar_button_protected<button_type, python_toolbar_button_trampoline<button_type>>(button);
    python_control_binding::bind_attribute<button_type>(button, "separator", &button_type::get_separator, &button_type::set_separator);
    python_control_binding::bind_event<button_type>(button, "on_icon_changed", &button_type::on_icon_changed);

    auto get_icon = [](const button_type &self)
    {
        return const_pointer_cast<drawing_image>(self.get_icon());
    };

    button.def_property("icon", get_icon, &button_type::set_icon);

    auto get_index = [](py::ssize_t index, size_t count, bool inserting = false)
    {
        if(count > static_cast<size_t>(numeric_limits<py::ssize_t>::max()))
        {
            python_error::raise_error(py::handle(PyExc_IndexError), "item_index_out_of_range");
        }

        auto size = static_cast<py::ssize_t>(count);

        if(index < py::ssize_t{0})
        {
            index += size;
        }

        if(inserting)
        {
            return static_cast<size_t>(clamp(index, py::ssize_t{0}, size));
        }

        if((index < py::ssize_t{0}) || (index >= size))
        {
            python_error::raise_error(py::handle(PyExc_IndexError), "item_index_out_of_range");
        }

        return static_cast<size_t>(index);
    };

    auto get_item = [get_index](collection_type &collection, py::handle key)
    {
        button_type *item = nullptr;

        if(py::isinstance<py::str>(key))
        {
            auto name = py::cast<u32string>(key);

            if(!collection.contains(name))
            {
                python_error::raise_error(py::handle(PyExc_KeyError), "item_not_in_collection");
            }

            item = &collection.get_item(name);
        }
        else
        {
            item = &collection.get_item(get_index(py::cast<py::ssize_t>(key), collection.get_size()));
        }

        return dynamic_pointer_cast<button_type>(item->shared_from_this());
    };

    auto get_item_list = [](const collection_type &collection)
    {
        py::list result;

        for(auto item : collection.get_item_list())
        {
            result.append(py::cast(dynamic_pointer_cast<button_type>(item->shared_from_this())));
        }

        return result;
    };

    auto contains_item = [](const collection_type &collection, py::handle key)
    {
        return py::isinstance<py::str>(key) ? collection.contains(py::cast<u32string>(key)) : (py::isinstance<button_type>(key) && collection.contains(py::cast<button_type &>(key)));
    };

    auto add_item = [](collection_type &collection, py::object value)
    {
        py::object object = py::isinstance<py::str>(value) ? py::type::of<button_type>()(value) : value;
        auto item = object.cast<shared_ptr<button_type>>();
        collection.add(item);
        return object;
    };

    py::class_<collection_type, py::smart_holder>(module, "toolbar_button_collection", py::dynamic_attr(), py::custom_type_setup(&python_collection_binding::configure_gc_type))
    .def("__len__", &collection_type::get_size)
    .def("__contains__", contains_item)

    .def("__getitem__", [get_item_list](const collection_type &collection, const py::slice &selection)
    {
        return py::object(get_item_list(collection)[selection]);
    })

    .def("__getitem__", get_item)

    .def("__iter__", [get_item_list](const collection_type &collection)
    {
        return get_item_list(collection).attr("__iter__")();
    })

    .def("index_of", [get_item](collection_type &collection, py::handle key)
    {
        if(py::isinstance<button_type>(key))
        {
            return collection.get_index(py::cast<button_type &>(key));
        }

        return collection.get_index(*get_item(collection, key));
    })

    .def("add", add_item)
    .def("append", add_item)
    .def("add_button", add_item, py::arg("item"))

    .def("add_separator", [](collection_type &collection, const u32string &name)
    {
        auto object = py::type::of<button_type>()(name);
        auto item = object.cast<shared_ptr<button_type>>();
        item->set_separator(true);
        collection.add(item);
        return object;
    },
    py::arg("name"))

    .def("remove_at", [get_index](collection_type &collection, py::ssize_t index)
    {
        return collection.remove(get_index(index, collection.get_size()));
    })

    .def("insert", [get_index](collection_type &collection, py::ssize_t index, py::object value)
    {
        py::object object = py::isinstance<py::str>(value) ? py::type::of<button_type>()(value) : value;
        auto item = object.cast<shared_ptr<button_type>>();
        collection.insert(get_index(index, collection.get_size(), true), item);
        return object;
    },
    py::arg("index"), py::arg("item"))

    .def("remove", [get_item](collection_type &collection, py::handle key)
    {
        if(py::isinstance<button_type>(key))
        {
            return collection.remove(py::cast<button_type &>(key));
        }

        return collection.remove(*get_item(collection, key));
    })

    .def("pop", [get_index](collection_type &collection, py::ssize_t index)
    {
        return collection.remove(get_index(index, collection.get_size()));
    },
    py::arg("index") = -1)

    .def("__delitem__", [get_item](collection_type &collection, py::handle key)
    {
        collection.remove(*get_item(collection, key));
    })

    .def("clear", &collection_type::clear);
    using bar_type = easyvrui::toolbar;
    py::class_<bar_type, easyvrui::container_control, python_toolbar_trampoline<bar_type>, py::smart_holder> bar(module, "toolbar", py::dynamic_attr());
    bar.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<bar_type>(bar);
    python_control_binding::bind_toolbar_protected<bar_type, python_toolbar_trampoline<bar_type>>(bar);
    python_control_binding::bind_attribute<bar_type>(bar, "tool_size", &bar_type::get_tool_size, &bar_type::set_tool_size);
    python_control_binding::bind_attribute<bar_type>(bar, "spacing", &bar_type::get_spacing, &bar_type::set_spacing);
    python_control_binding::bind_event<bar_type>(bar, "on_spacing_changed", &bar_type::on_spacing_changed);
    python_control_binding::bind_event<bar_type>(bar, "on_tool_size_changed", &bar_type::on_tool_size_changed);

    bar.def_property_readonly("button_list", [](py::object owner)
    {
        auto &self = owner.cast<bar_type &>();
        return python_collection_binding::get_reference(owner, py::cast(&self.get_button_list(), py::return_value_policy::reference));
    });
}