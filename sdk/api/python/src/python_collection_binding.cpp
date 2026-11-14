#include "python_collection_binding.h"
#include "python_error.h"
#include "easyvr/control/control.h"
#include "easyvr/control/control_collection.h"
#include "easyvr/control/item_collection.h"
#include "easyvr/control/tabpage.h"
#include "easyvr/control/tabpage_collection.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>

namespace py = pybind11;
using namespace std;

size_t python_collection_binding::get_index(py::ssize_t index, size_t count, bool inserting)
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

class python_collection_binding::collection_binding
{
    private:
        template <typename collection_type, typename key_type>
        static auto &get_native_item(collection_type &collection, const key_type &key)
        {
            if constexpr(is_same_v<remove_cv_t<collection_type>, easyvr::control_collection>)
            {
                return collection.get_control(key);
            }
            else
            {
                return collection.get_page(key);
            }
        }

        template <typename collection_type>
        static py::object get_item(py::object self, py::handle key)
        {
            auto &collection = self.cast<collection_type &>();

            if(py::isinstance<py::str>(key))
            {
                auto name = py::cast<u32string>(key);

                if(!collection.contains(name))
                {
                    python_error::raise_error(py::handle(PyExc_KeyError), "item_not_in_collection", {py::cast<string>(py::str(key))});
                }

                return py::cast(&get_native_item(collection, name), py::return_value_policy::reference_internal, self);
            }

            size_t index = python_collection_binding::get_index(py::cast<py::ssize_t>(key), collection.get_size());
            return py::cast(&get_native_item(collection, index), py::return_value_policy::reference_internal, self);
        }

        template <typename collection_type>
        static size_t get_item_index(collection_type &collection, py::handle key)
        {
            if(py::isinstance<py::int_>(key))
            {
                return python_collection_binding::get_index(py::cast<py::ssize_t>(key), collection.get_size());
            }

            if(py::isinstance<py::str>(key))
            {
                return collection.get_index(get_native_item(collection, py::cast<u32string>(key)));
            }

            if constexpr(is_same_v<collection_type, easyvr::tabpage_collection>)
            {
                return collection.get_index(py::cast<easyvr::tabpage &>(key));
            }
            else
            {
                return collection.get_index(py::cast<easyvr::control &>(key));
            }
        }

        template <typename collection_type>
        static bool contains_item(const collection_type &collection, py::handle key)
        {
            if(py::isinstance<py::str>(key))
            {
                return collection.contains(py::cast<u32string>(key));
            }

            if constexpr(is_same_v<collection_type, easyvr::tabpage_collection>)
            {
                return py::isinstance<easyvr::tabpage>(key) && collection.contains(py::cast<easyvr::tabpage &>(key));
            }
            else
            {
                return py::isinstance<easyvr::control>(key) && collection.contains(py::cast<easyvr::control &>(key));
            }
        }

        template <typename collection_type>
        static py::list get_item_list(py::object self)
        {
            auto &collection = self.cast<collection_type &>();
            py::list result;

            for(size_t index = 0u;index < collection.get_size();index++)
            {
                result.append(py::cast(&get_native_item(collection, index), py::return_value_policy::reference_internal, self));
            }

            return result;
        }

        template <typename collection_type>
        static py::object remove_item(py::object self, py::handle key)
        {
            auto &collection = self.cast<collection_type &>();
            size_t index = get_item_index(collection, key);
            return py::cast(collection.remove(index));
        }

        template <typename collection_type>
        static void bind_collection(py::module_ &module, const char *name)
        {
            constexpr const char *GETTER_NAME = is_same_v<collection_type, easyvr::control_collection> ? "get_control" : "get_page";
            auto binding = py::class_<collection_type, py::smart_holder>(module, name);
            binding
            .def("__len__", &collection_type::get_size)
            .def("get_size", &collection_type::get_size)
            .def("is_empty", &collection_type::is_empty)
            .def("clear", &collection_type::clear)
            .def("__contains__", &contains_item<collection_type>)
            .def("contains", &contains_item<collection_type>)
            .def("__getitem__", &get_item<collection_type>)

            .def(GETTER_NAME, [](py::object self, py::object key, py::object fallback)
            {
                if(py::isinstance<py::str>(key) && !self.cast<collection_type &>().contains(key.cast<u32string>()))
                {
                    return fallback;
                }

                try
                {
                    return get_item<collection_type>(self, key);
                }
                catch(const py::error_already_set &error)
                {
                    if(error.matches(PyExc_IndexError))
                    {
                        return fallback;
                    }

                    throw;
                }
            },
            py::arg("key"), py::arg("default") = py::none())
            .def("get_index", &get_item_index<collection_type>)
            .def("remove", &remove_item<collection_type>)

            .def("pop", [](py::object self, py::ssize_t index)
            {
                return remove_item<collection_type>(self, py::int_(index));
            },
            py::arg("index") = -1)

            .def("__delitem__", [](py::object self, py::object key)
            {
                remove_item<collection_type>(self, key);
            })

            .def("get_item_list", &get_item_list<collection_type>)

            .def("get_key_list", [](const collection_type &collection)
            {
                py::list key_list;

                for(size_t index = 0u;index < collection.get_size();index++)
                {
                    key_list.append(py::cast(get_native_item(collection, index).get_name()));
                }

                return key_list;
            })

            .def("__iter__", [](py::object self)
            {
                return get_item_list<collection_type>(self).attr("__iter__")();
            });

            if constexpr(is_same_v<collection_type, easyvr::control_collection>)
            {
                auto add = [](collection_type &collection, py::object item)
                {
                    collection.add(item.cast<shared_ptr<easyvr::control>>());
                    return item;
                };

                binding
                .def("add", add, py::arg("item"))
                .def("append", add, py::arg("item"))

                .def("insert", [](collection_type &collection, py::ssize_t index, py::object item)
                {
                    collection.insert(python_collection_binding::get_index(index, collection.get_size(), true), item.cast<shared_ptr<easyvr::control>>());
                    return item;
                },
                py::arg("index"), py::arg("item"))

                .def("extend", [](collection_type &collection, py::iterable item_list)
                {
                    for(auto item : item_list)
                    {
                        collection.add(py::cast<shared_ptr<easyvr::control>>(item));
                    }
                });
            }
            else
            {
                auto add = [](collection_type &collection, py::object page, const u32string &text)
                {
                    collection.add(page.cast<shared_ptr<easyvr::tabpage>>(), text);
                    return page;
                };

                binding.def("add", add, py::arg("page"), py::arg("text") = u32string{}).def("append", add, py::arg("page"), py::arg("text") = u32string{})

                .def("insert", [](collection_type &collection, py::ssize_t index, py::object page, const u32string &text)
                {
                    collection.insert(python_collection_binding::get_index(index, collection.get_size(), true), page.cast<shared_ptr<easyvr::tabpage>>(), text);
                    return page;
                },
                py::arg("index"), py::arg("page"), py::arg("text") = u32string{})

                .def("extend", [](collection_type &collection, py::iterable page_list)
                {
                    for(auto page : page_list)
                    {
                        collection.add(py::cast<shared_ptr<easyvr::tabpage>>(page), u32string{});
                    }
                })

                .def("get_text", [](collection_type &collection, py::object key)
                {
                    return collection.get_text(get_item_index(collection, key));
                })

                .def("set_text", [](collection_type &collection, py::object key, const u32string &text)
                {
                    collection.set_text(get_item_index(collection, key), text);
                });
            }
        }

    public:
        static void bind_type_list(py::module_ &module)
        {
            bind_collection<easyvr::control_collection>(module, "control_collection");
            bind_collection<easyvr::tabpage_collection>(module, "tabpage_collection");
        }
};

void python_collection_binding::bind_type_list(py::module_ &module)
{
    collection_binding::bind_type_list(module);
    py::class_<easyvr::item_collection, py::smart_holder>(module, "item_collection")
    .def("add", &easyvr::item_collection::add)
    .def("append", &easyvr::item_collection::add)

    .def("insert", [](easyvr::item_collection &item_list, py::ssize_t index, const u32string &value)
    {
        item_list.insert(get_index(index, item_list.get_size(), true), value);
    })

    .def("extend", [](easyvr::item_collection &item_list, py::iterable value_list)
    {
        for(auto value : value_list)
        {
            item_list.add(py::cast<u32string>(value));
        }
    })

    .def("assign", &easyvr::item_collection::assign)
    .def("clear", &easyvr::item_collection::clear)
    .def("get_size", &easyvr::item_collection::get_size)
    .def("is_empty", &easyvr::item_collection::is_empty)
    .def("__len__", &easyvr::item_collection::get_size)
    .def("__contains__", &easyvr::item_collection::contains)
    .def("contains", &easyvr::item_collection::contains)
    .def("get_index", &easyvr::item_collection::get_index)
    .def("get_item_list", &easyvr::item_collection::get_item_list)

    .def("__getitem__", [](const easyvr::item_collection &item_list, py::ssize_t index)
    {
        return item_list.get_item(get_index(index, item_list.get_size()));
    })

    .def("get_item", [](const easyvr::item_collection &item_list, py::ssize_t index)
    {
        return item_list.get_item(get_index(index, item_list.get_size()));
    })

    .def("__setitem__", [](easyvr::item_collection &item_list, py::ssize_t index, const u32string &value)
    {
        auto value_list = item_list.get_item_list();
        value_list[get_index(index, value_list.size())] = value;
        item_list.assign(value_list);
    })

    .def("__delitem__", [](easyvr::item_collection &item_list, py::ssize_t index)
    {
        item_list.remove(get_index(index, item_list.get_size()));
    })

    .def("remove", [](easyvr::item_collection &item_list, py::object value)
    {
        return py::isinstance<py::str>(value) ? item_list.remove(value.cast<u32string>()) : item_list.remove(get_index(value.cast<py::ssize_t>(), item_list.get_size()));
    })

    .def("pop", [](easyvr::item_collection &item_list, py::ssize_t index)
    {
        return item_list.remove(get_index(index, item_list.get_size()));
    },
    py::arg("index") = -1)

    .def("__iter__", [](const easyvr::item_collection &item_list)
    {
        return py::cast(item_list.get_item_list()).attr("__iter__")();
    });
}