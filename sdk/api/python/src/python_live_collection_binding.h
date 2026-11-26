#pragma once

#include "python_collection_binding.h"
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

class python_live_collection_binding
{
    private:
        template <typename collection_type>
        static pybind11::list create_snapshot(const collection_type &value)
        {
            pybind11::list item_list;

            for(std::size_t index = 0u;index < value.get_size();index++)
            {
                item_list.append(pybind11::cast(value[index]));
            }

            return item_list;
        }

    public:
        template <typename collection_type, typename value_type, typename item_type>
        static pybind11::class_<collection_type> bind(pybind11::module_ &module, const char *name)
        {
            pybind11::class_<collection_type> type(module, name, pybind11::dynamic_attr());
            type.def("__len__", &collection_type::get_size)

            .def("__contains__", [](const collection_type &value, pybind11::handle item)
            {
                if constexpr(std::is_same_v<item_type, std::u32string>)
                {
                    return pybind11::isinstance<pybind11::str>(item) && value.contains(item.cast<item_type>());
                }
                else
                {
                    return pybind11::isinstance<item_type>(item) && value.contains(item.cast<const item_type &>());
                }
            })

            .def("__getitem__", [](const collection_type &value, pybind11::ssize_t index)
            {
                return pybind11::cast(value[python_collection_binding::get_index(index, value.get_size())]);
            })

            .def("__getitem__", [](const collection_type &value, const pybind11::slice &index)
            {
                return pybind11::object(create_snapshot(value)[index]);
            })

            .def("__iter__", [](const collection_type &value)
            {
                return create_snapshot(value).attr("__iter__")();
            })

            .def("add", &collection_type::add)
            .def("append", &collection_type::add)

            .def("insert", [](collection_type &value, pybind11::ssize_t index, value_type item)
            {
                value.insert(python_collection_binding::get_index(index, value.get_size(), true), std::move(item));
            })

            .def("remove_at", [](collection_type &value, pybind11::ssize_t index)
            {
                return value.remove(python_collection_binding::get_index(index, value.get_size()));
            })

            .def("remove", [](collection_type &value, pybind11::handle item)
            {
                if(pybind11::isinstance<pybind11::int_>(item))
                {
                    return value.remove(python_collection_binding::get_index(item.cast<pybind11::ssize_t>(), value.get_size()));
                }

                if constexpr(std::is_same_v<item_type, std::u32string>)
                {
                    return value.remove(item.cast<item_type>());
                }
                else
                {
                    return value.remove(item.cast<item_type &>());
                }
            })

            .def("index_of", &collection_type::get_index)
            .def("assign", &collection_type::assign)
            .def("clear", &collection_type::clear);
            return type;
        }

        template <typename collection_type, typename item_type>
        static void bind_cell_edit(pybind11::class_<collection_type> &type)
        {
            type.def("__setitem__", [](collection_type &value, pybind11::ssize_t index, const item_type &item)
            {
                value.set_cell(python_collection_binding::get_index(index, value.get_size()), item);
            })

            .def("__delitem__", [](collection_type &value, pybind11::ssize_t index)
            {
                value.remove(python_collection_binding::get_index(index, value.get_size()));
            });
        }
};