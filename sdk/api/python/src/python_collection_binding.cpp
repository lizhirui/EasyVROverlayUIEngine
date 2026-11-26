#include "python_collection_binding.h"
#include "python_control_collection_trampoline.h"
#include "python_tabpage_collection_trampoline.h"
#include "python_protected_access.h"
#include "python_error.h"
#include "easyvrui/control/container_control.h"
#include "easyvrui/control/control.h"
#include "easyvrui/control/control_collection.h"
#include "easyvrui/control/item_collection.h"
#include "easyvrui/control/tabpage.h"
#include "easyvrui/control/tabpage_collection.h"
#include "easyvrui/control/tabcontrol.h"
#include "_internal/binding_support.h"
#include "easyvrui/control/menubar.h"
#include "python_window_trampoline.h"
#include <Python.h>
#include <pybind11/stl.h>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

namespace py = pybind11;
using namespace std;

void python_collection_binding::configure_gc_type(PyHeapTypeObject *type)
{
    type->ht_type.tp_traverse = &traverse_owner;
    type->ht_type.tp_clear = &clear_owner;
}

bool python_collection_binding::get_python_dictionary_visited(PyObject *self, traverseproc callback)
{
    auto *type = Py_TYPE(self);
    auto *base = type;

    while((base != nullptr) && (base->tp_traverse != callback))
    {
        base = base->tp_base;
    }

    return ((base != nullptr) && (base != type)) && (type->tp_dictoffset != base->tp_dictoffset);
}

int32_t python_collection_binding::visit_trampoline(const shared_ptr<easyvrui::control> &item, void *state)
{
    // A trampoline's shared-pointer deleter holds one reference to its Python object.
    auto *owner = get_deleter<py::detail::smart_holder_type_caster_support::shared_ptr_trampoline_self_life_support>(item);
    const auto &traversal = *static_cast<pair<visitproc, void *> *>(state);
    return owner ? traversal.first(owner->self, traversal.second) : 0;
}

int python_collection_binding::traverse_owner(PyObject *self, visitproc visit, void *argument)
{
    // Python subtype_traverse visits its managed dictionary before the base slot.
    int32_t result = get_python_dictionary_visited(self, &traverse_owner) ? visit(reinterpret_cast<PyObject *>(Py_TYPE(self)), argument) : py::detail::pybind11_traverse(self, visit, argument);

    if(result != 0)
    {
        return result;
    }

    auto *instance = reinterpret_cast<py::detail::instance *>(self);
    pair<visitproc, void *> context{visit, argument};

    for(auto &value : py::detail::values_and_holders(instance))
    {
        if(!value || !value.holder_constructed())
        {
            continue;
        }

        const auto &type = *value.type->cpptype;
        const easyvrui::control_collection *collection = nullptr;

        if(type == typeid(easyvrui::control_collection))
        {
            collection = value.value_ptr<easyvrui::control_collection>();
        }
        else if(type == typeid(easyvrui::tabpage_collection))
        {
            collection = value.value_ptr<easyvrui::tabpage_collection>();
        }

        if(collection && !value.holder<py::smart_holder>().vptr_is_using_noop_deleter)
        {
            int32_t status = easyvrui::binding_support::visit_owned_control(*collection, &visit_trampoline, &context);

            if(status != 0)
            {
                return status;
            }
        }
    }

    return py::detail::with_internals([&](py::detail::internals &state)
    {
        auto iterator = state.patients.find(self);

        if(iterator != state.patients.end())
        {
            for(auto *owner : iterator->second)
            {
                int32_t status = visit(owner, argument);

                if(status != 0)
                {
                    return status;
                }
            }
        }

        return int32_t{0};
    });
}

int python_collection_binding::traverse_control_owner(PyObject *self, visitproc visit, void *argument)
{
    int32_t status = get_python_dictionary_visited(self, &traverse_control_owner) ? visit(reinterpret_cast<PyObject *>(Py_TYPE(self)), argument) : py::detail::pybind11_traverse(self, visit, argument);

    if(status != 0)
    {
        return status;
    }

    auto *instance = reinterpret_cast<py::detail::instance *>(self);
    auto *control_type = reinterpret_cast<PyTypeObject *>(py::type::of<easyvrui::control_base>().ptr());

    for(auto &value : py::detail::values_and_holders(instance))
    {
        if(PyType_IsSubtype(value.type->type, control_type) == 0)
        {
            continue;
        }

        if(!value || !value.holder_constructed())
        {
            return 0;
        }

        py::detail::make_caster<easyvrui::control_base> caster;

        if(!caster.load(py::handle(self), false))
        {
            return 0;
        }

        auto *source = py::detail::cast_op<easyvrui::control_base *>(caster);
        pair<visitproc, void *> context{visit, argument};

        if(auto window = dynamic_cast<const python_window_trampoline<> *>(source))
        {
            if(const auto &menu = window->get_retained_menu_override(); menu)
            {
                int32_t result = visit_trampoline(menu, &context);

                if(result != 0)
                {
                    return result;
                }
            }
        }

        return source ? easyvrui::binding_support::visit_owned_control(*source, &visit_trampoline, &context) : 0;
    }

    return 0;
}

int python_collection_binding::clear_owner(PyObject *self)
{
    auto *instance = reinterpret_cast<py::detail::instance *>(self);
    // Release the native collection while every owner edge is still retained.
    // Its destructor can access the owner even after its entry list is empty.

    for(auto &value : py::detail::values_and_holders(instance))
    {
        if(value)
        {
            if(value.instance_registered())
            {
                py::detail::deregister_instance(instance, value.value_ptr(), value.type);
                value.set_instance_registered(false);
            }

            if(instance->owned || value.holder_constructed())
            {
                value.type->dealloc(value);
            }
        }
        else if(value.holder_constructed())
        {
            value.type->dealloc(value);
        }
    }

    int32_t result = py::detail::pybind11_clear(self);

    if(instance->has_patients)
    {
        py::detail::clear_patients(self);
    }

    return result;
}

py::object python_collection_binding::get_reference(py::handle owner, py::object collection)
{
    auto dictionary = collection.attr("__dict__").cast<py::dict>();
    constexpr const char *OWNER_KEY = "_native_collection_owner";

    if(!dictionary.contains(OWNER_KEY))
    {
        dictionary[OWNER_KEY] = owner;
    }

    return collection;
}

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
            if constexpr(is_same_v<remove_cv_t<collection_type>, easyvrui::control_collection>)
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

            if constexpr(is_same_v<collection_type, easyvrui::tabpage_collection>)
            {
                return collection.get_index(py::cast<easyvrui::tabpage &>(key));
            }
            else
            {
                return collection.get_index(py::cast<easyvrui::control &>(key));
            }
        }

        template <typename collection_type>
        static bool contains_item(const collection_type &collection, py::handle key)
        {
            if(py::isinstance<py::str>(key))
            {
                return collection.contains(py::cast<u32string>(key));
            }

            if constexpr(is_same_v<collection_type, easyvrui::tabpage_collection>)
            {
                return py::isinstance<easyvrui::tabpage>(key) && collection.contains(py::cast<easyvrui::tabpage &>(key));
            }
            else
            {
                return py::isinstance<easyvrui::control>(key) && collection.contains(py::cast<easyvrui::control &>(key));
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
            return py::cast(collection.collection_type::remove(index));
        }

        template <typename collection_type>
        static void bind_collection(py::module_ &module, const char *name)
        {
            using alias_type = conditional_t<is_same_v<collection_type, easyvrui::tabpage_collection>, python_tabpage_collection_trampoline<collection_type>, python_control_collection_trampoline<collection_type>>;
            using owner_type = conditional_t<is_same_v<collection_type, easyvrui::tabpage_collection>, easyvrui::tabcontrol, easyvrui::container_control>;

            auto binding = [&]()
            {
                if constexpr(is_same_v<collection_type, easyvrui::tabpage_collection>)
                {
                    return py::class_<collection_type, easyvrui::control_collection, alias_type, py::smart_holder>(module, name, py::dynamic_attr(), py::custom_type_setup(&python_collection_binding::configure_gc_type));
                }
                else
                {
                    return py::class_<collection_type, alias_type, py::smart_holder>(module, name, py::dynamic_attr(), py::custom_type_setup(&python_collection_binding::configure_gc_type));
                }
            }();

            binding
            .def(py::init_alias<owner_type &>(), py::arg("owner"), py::keep_alive<1u, 2u>())
            .def("__getattribute__", &python_protected_access::get_attribute)
            .def("__len__", &collection_type::get_size)

            .def("clear", [](collection_type &collection)
            {
                collection.collection_type::clear();
            })

            .def("__contains__", &contains_item<collection_type>)

            .def("__getitem__", [](py::object self, const py::slice &selection)
            {
                return py::object(get_item_list<collection_type>(self)[selection]);
            })

            .def("__getitem__", &get_item<collection_type>)
            .def("index_of", &get_item_index<collection_type>)

            .def("remove_at", [](py::object self, py::ssize_t index)
            {
                return remove_item<collection_type>(self, py::int_(index));
            })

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

            .def("__iter__", [](py::object self)
            {
                return get_item_list<collection_type>(self).attr("__iter__")();
            });

            if constexpr(is_same_v<collection_type, easyvrui::control_collection>)
            {
                auto add = [](collection_type &collection, py::object item)
                {
                    collection.add(item.cast<shared_ptr<easyvrui::control>>());
                    return item;
                };

                binding
                .def("add", add, py::arg("item"))
                .def("append", add, py::arg("item"))

                .def("insert", [](collection_type &collection, py::ssize_t index, py::object item)
                {
                    collection.easyvrui::control_collection::insert(python_collection_binding::get_index(index, collection.get_size(), true), item.cast<shared_ptr<easyvrui::control>>());
                    return item;
                },
                py::arg("index"), py::arg("item"))

                .def("extend", [](collection_type &collection, py::iterable item_list)
                {
                    for(auto item : item_list)
                    {
                        collection.add(py::cast<shared_ptr<easyvrui::control>>(item));
                    }
                });
            }
            else
            {
                auto add = [](collection_type &collection, py::object page)
                {
                    collection.easyvrui::tabpage_collection::add(page.cast<shared_ptr<easyvrui::control>>());
                    return page;
                };

                binding.def("add", add, py::arg("page")).def("append", add, py::arg("page"))

                .def("insert", [](collection_type &collection, py::ssize_t index, py::object page)
                {
                    collection.easyvrui::tabpage_collection::insert(python_collection_binding::get_index(index, collection.get_size(), true), page.cast<shared_ptr<easyvrui::control>>());
                    return page;
                },
                py::arg("index"), py::arg("page"))

                .def("extend", [](collection_type &collection, py::iterable page_list)
                {
                    for(auto page : page_list)
                    {
                        collection.add(py::cast<shared_ptr<easyvrui::control>>(page));
                    }
                });
            }

            for(const char *method_name : {"get_owner", "release_control_list", "notify_control_added", "notify_control_removed"})
            {
                python_protected_access::mark_method(binding, method_name);
            }

            binding.def("get_owner", [](py::object self)
            {
                python_protected_access::require_access(self, "get_owner");
                auto &alias = self.cast<alias_type &>();
                return py::cast(&alias.call_base_get_owner(), py::return_value_policy::reference);
            });

            binding.def("release_control_list", [](py::object self)
            {
                python_protected_access::require_access(self, "release_control_list");
                self.cast<alias_type &>().call_base_release_control_list();
            });

            binding.def("notify_control_added", [](py::object self, easyvrui::control &item, size_t index)
            {
                python_protected_access::require_access(self, "notify_control_added");
                self.cast<alias_type &>().call_base_notify_control_added(item, index);
            },
            py::arg("item"), py::arg("index"));

            binding.def("notify_control_removed", [](py::object self, easyvrui::control &item, size_t index, bool clearing)
            {
                python_protected_access::require_access(self, "notify_control_removed");
                self.cast<alias_type &>().call_base_notify_control_removed(item, index, clearing);
            },
            py::arg("item"), py::arg("index"), py::arg("clearing"));
        }

    public:
        static void bind_type_list(py::module_ &module)
        {
            bind_collection<easyvrui::control_collection>(module, "control_collection");
            bind_collection<easyvrui::tabpage_collection>(module, "tabpage_collection");
        }
};

void python_collection_binding::bind_type_list(py::module_ &module)
{
    auto *owner_type = reinterpret_cast<PyTypeObject *>(py::type::of<easyvrui::control_base>().ptr());

    for(auto entry : module.attr("__dict__").cast<py::dict>())
    {
        if(PyType_Check(entry.second.ptr()) != 0)
        {
            auto *type = reinterpret_cast<PyTypeObject *>(entry.second.ptr());

            if((PyType_IsSubtype(type, owner_type) != 0) && (type->tp_traverse == &py::detail::pybind11_traverse))
            {
                type->tp_traverse = &traverse_control_owner;
            }
        }
    }

    collection_binding::bind_type_list(module);
    py::class_<easyvrui::item_collection, py::smart_holder>(module, "item_collection", py::dynamic_attr(), py::custom_type_setup(&configure_gc_type))
    .def("add", &easyvrui::item_collection::add)
    .def("append", &easyvrui::item_collection::add)

    .def("insert", [](easyvrui::item_collection &item_list, py::ssize_t index, const u32string &value)
    {
        item_list.insert(get_index(index, item_list.get_size(), true), value);
    })

    .def("extend", [](easyvrui::item_collection &item_list, py::iterable value_list)
    {
        for(auto value : value_list)
        {
            item_list.add(py::cast<u32string>(value));
        }
    })

    .def("assign", &easyvrui::item_collection::assign)
    .def("clear", &easyvrui::item_collection::clear)
    .def("__len__", &easyvrui::item_collection::get_size)
    .def("__contains__", &easyvrui::item_collection::contains)
    .def("index_of", &easyvrui::item_collection::get_index)

    .def("__getitem__", [](const easyvrui::item_collection &item_list, const py::slice &selection)
    {
        return py::object(py::cast(item_list.get_item_list())[selection]);
    })

    .def("__getitem__", [](const easyvrui::item_collection &item_list, const u32string &value)
    {
        if(!item_list.contains(value))
        {
            python_error::raise_error(py::handle(PyExc_KeyError), "item_not_in_collection");
        }

        return value;
    })

    .def("__getitem__", [](const easyvrui::item_collection &item_list, py::ssize_t index)
    {
        return item_list.get_item(get_index(index, item_list.get_size()));
    })

    .def("__setitem__", [](easyvrui::item_collection &item_list, py::ssize_t index, const u32string &value)
    {
        auto value_list = item_list.get_item_list();
        value_list[get_index(index, value_list.size())] = value;
        item_list.assign(value_list);
    })

    .def("__delitem__", [](easyvrui::item_collection &item_list, py::ssize_t index)
    {
        item_list.remove(get_index(index, item_list.get_size()));
    })

    .def("remove", [](easyvrui::item_collection &item_list, py::object value)
    {
        return py::isinstance<py::str>(value) ? item_list.remove(value.cast<u32string>()) : item_list.remove(get_index(value.cast<py::ssize_t>(), item_list.get_size()));
    })

    .def("remove_at", [](easyvrui::item_collection &item_list, py::ssize_t index)
    {
        return item_list.remove(get_index(index, item_list.get_size()));
    })

    .def("pop", [](easyvrui::item_collection &item_list, py::ssize_t index)
    {
        return item_list.remove(get_index(index, item_list.get_size()));
    },
    py::arg("index") = -1)

    .def("__iter__", [](const easyvrui::item_collection &item_list)
    {
        return py::cast(item_list.get_item_list()).attr("__iter__")();
    });
}