#include "python_menu_binding.h"
#include "python_control_binding.h"
#include "python_container_trampoline.h"
#include "python_error.h"
#include "drawing_image.h"
#include "easyvr/control/menubar.h"
#include "easyvr/control/menuitem.h"
#include "easyvr/control/window.h"
#include <pybind11/stl.h>
#include <algorithm>
#include <limits>
#include <cstddef>
#include <memory>
#include <string>

namespace py = pybind11;
using namespace std;

size_t python_menu_binding::get_index(py::ssize_t index, size_t count, bool inserting)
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
}

void python_menu_binding::bind_type_list(py::module_ &module)
{
    using collection_type = easyvr::menuitem_collection;

    auto get_item = [](py::object self, py::handle key)
    {
        auto &collection = self.cast<collection_type &>();
        easyvr::menuitem *item = nullptr;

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
            item = &collection.get_item(python_menu_binding::get_index(py::cast<py::ssize_t>(key), collection.get_size()));
        }

        return py::cast(item, py::return_value_policy::reference_internal, self);
    };

    auto get_item_list = [](py::object self)
    {
        py::list result;
        auto &collection = self.cast<collection_type &>();

        for(auto item : collection.get_item_list())
        {
            result.append(py::cast(item, py::return_value_policy::reference_internal, self));
        }

        return result;
    };

    auto add_item = [](collection_type &collection, py::object item)
    {
        collection.add(item.cast<shared_ptr<easyvr::menuitem>>());
        return item;
    };

    auto contains_item = [](const collection_type &collection, py::handle key)
    {
        return py::isinstance<py::str>(key) ? collection.contains(py::cast<u32string>(key)) : (py::isinstance<easyvr::menuitem>(key) && collection.contains(py::cast<easyvr::menuitem &>(key)));
    };

    auto get_index = [](collection_type &collection, py::handle key)
    {
        if(py::isinstance<py::int_>(key))
        {
            return python_menu_binding::get_index(py::cast<py::ssize_t>(key), collection.get_size());
        }

        if(py::isinstance<py::str>(key))
        {
            return collection.get_index(collection.get_item(py::cast<u32string>(key)));
        }

        return collection.get_index(py::cast<easyvr::menuitem &>(key));
    };

    py::class_<collection_type, py::smart_holder>(module, "menuitem_collection")
    .def("__len__", &collection_type::get_size)
    .def("get_size", &collection_type::get_size)
    .def("is_empty", &collection_type::is_empty)
    .def("clear", &collection_type::clear)
    .def("__contains__", contains_item)
    .def("contains", contains_item)
    .def("__getitem__", get_item)
    .def("get_item", get_item)
    .def("get_index", get_index)
    .def("get_item_list", get_item_list)
    .def("add", add_item)
    .def("append", add_item)

    .def("insert", [](collection_type &collection, py::ssize_t index, py::object item)
    {
        collection.insert(python_menu_binding::get_index(index, collection.get_size(), true), item.cast<shared_ptr<easyvr::menuitem>>());
        return item;
    },
    py::arg("index"), py::arg("item"))

    .def("extend", [](collection_type &collection, py::iterable item_list)
    {
        for(auto item : item_list)
        {
            collection.add(py::cast<shared_ptr<easyvr::menuitem>>(item));
        }
    })

    .def("remove", [get_index](collection_type &collection, py::handle key)
    {
        return collection.remove(get_index(collection, key));
    })

    .def("pop", [](collection_type &collection, py::ssize_t index)
    {
        return collection.remove(python_menu_binding::get_index(index, collection.get_size()));
    },
    py::arg("index") = -1)

    .def("__delitem__", [get_index](collection_type &collection, py::handle key)
    {
        collection.remove(get_index(collection, key));
    })

    .def("__iter__", [get_item_list](py::object self)
    {
        return get_item_list(self).attr("__iter__")();
    });

    using container_type = easyvr::menu_container;
    py::class_<container_type, easyvr::container_control, py::smart_holder> container(module, "menu_container", py::dynamic_attr());
    container.def_property_readonly("item_list", [](container_type &self) -> collection_type &
    {
        return self.item_list;
    },
    py::return_value_policy::reference_internal);
    container.def("get_child_count", &container_type::get_child_count);
    container.def("get_child", py::overload_cast<size_t>(&container_type::get_child, py::const_), py::return_value_policy::reference_internal);
    container.def("get_child", py::overload_cast<const u32string &>(&container_type::get_child, py::const_), py::return_value_policy::reference_internal);
    container.def("contains_child", py::overload_cast<const easyvr::control &>(&container_type::contains_child, py::const_));
    container.def("contains_child", py::overload_cast<const u32string &>(&container_type::contains_child, py::const_));
    container.def("get_child_index", &container_type::get_child_index);

    container.def("insert_child", [](container_type &self, size_t index, shared_ptr<easyvr::control> child, const u32string &text)
    {
        self.insert_child(index, move(child), text);
    },
    py::arg("index"), py::arg("child"), py::arg("text") = u32string{});
    container.def("remove_child", &container_type::remove_child);
    container.def("clear_child_list", &container_type::clear_child_list);
    container.def("set_child_text", &container_type::set_child_text);
    container.def("get_child_text", &container_type::get_child_text);
    container.def("get_child_collection_name", &container_type::get_child_collection_name);
    container.def("get_child_reference_name", &container_type::get_child_reference_name);
    container.def("get_menubar", &container_type::get_menubar, py::return_value_policy::reference_internal);
    python_control_binding::bind_event<container_type>(container, "on_item_added", &container_type::on_item_added);
    python_control_binding::bind_event<container_type>(container, "on_item_removed", &container_type::on_item_removed);
    using item_type = easyvr::menuitem;
    py::class_<item_type, container_type, python_container_trampoline<item_type>, py::smart_holder> item(module, "menuitem", py::dynamic_attr());
    item.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<item_type>(item);
    python_control_binding::bind_property_table<item_type>(item);
    python_control_binding::bind_state<item_type>(item);
    item.def_property_readonly("submenu", py::overload_cast<>(&item_type::get_submenu), py::return_value_policy::reference_internal);
    item.def("get_submenu", py::overload_cast<>(&item_type::get_submenu), py::return_value_policy::reference_internal);

    auto get_icon = [](const item_type &self)
    {
        return const_pointer_cast<drawing_image>(self.get_icon());
    };

    item.def_property("icon", get_icon, &item_type::set_icon);
    item.def("get_icon", get_icon);
    item.def("set_icon", &item_type::set_icon);
    python_control_binding::bind_event<item_type>(item, "on_text_changed", &item_type::on_text_changed);
    python_control_binding::bind_event<item_type>(item, "on_icon_changed", &item_type::on_icon_changed);
    python_control_binding::bind_event<item_type>(item, "on_shortcut_changed", &item_type::on_shortcut_changed);
    python_control_binding::bind_event<item_type>(item, "on_checkable_changed", &item_type::on_checkable_changed);
    python_control_binding::bind_event<item_type>(item, "on_checked_changed", &item_type::on_checked_changed);
    python_control_binding::bind_event<item_type>(item, "on_separator_changed", &item_type::on_separator_changed);
    python_control_binding::bind_event<item_type>(item, "on_opening", &item_type::on_opening);
    python_control_binding::bind_event<item_type>(item, "on_closed", &item_type::on_closed);
    using bar_type = easyvr::menubar;
    py::class_<bar_type, container_type, python_container_trampoline<bar_type>, py::smart_holder> bar(module, "menubar", py::dynamic_attr());
    bar.def(py::init_alias<const u32string &>(), py::arg("name"));
    python_control_binding::bind_render<bar_type>(bar);
    python_control_binding::bind_property_table<bar_type>(bar);
    python_control_binding::bind_state<bar_type>(bar);
    bar.def("open", &bar_type::open);
    bar.def("close", &bar_type::close, py::arg("restore_focus") = true);
    bar.def("get_is_open", &bar_type::get_is_open);
    bar.def("get_is_submenu_open", &bar_type::get_is_submenu_open);
    bar.def("invoke_item", &bar_type::invoke_item);
    bar.def("hover_item", &bar_type::hover_item);
    bar.def("handle_key", &bar_type::handle_key, py::arg("key"), py::arg("shift") = false, py::arg("ctrl") = false, py::arg("alt") = false, py::arg("meta") = false);
    python_control_binding::bind_event<bar_type>(bar, "on_font_changed", &bar_type::on_font_changed);
    python_control_binding::bind_event<bar_type>(bar, "on_row_height_changed", &bar_type::on_row_height_changed);
    python_control_binding::bind_event<bar_type>(bar, "on_opening", &bar_type::on_opening);
    python_control_binding::bind_event<bar_type>(bar, "on_closed", &bar_type::on_closed);
    auto window = py::reinterpret_borrow<py::class_<easyvr::window>>(module.attr("window"));
    window.def_property("menu", &easyvr::window::get_menu, &easyvr::window::set_menu);
    window.def("get_menu", &easyvr::window::get_menu);
    window.def("set_menu", &easyvr::window::set_menu);
    python_control_binding::bind_event<easyvr::window>(window, "on_menu_changed", &easyvr::window::on_menu_changed);
}