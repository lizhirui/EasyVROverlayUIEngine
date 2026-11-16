#include "python_protected_access.h"
#include "python_error.h"
#include <Python.h>
#include <pybind11/detail/type_caster_base.h>
#include <string>

pybind11::set python_protected_access::get_name_set(pybind11::handle type)
{
    pybind11::set result;

    if(pybind11::hasattr(type, KEY_PROTECTED_NAME_SET))
    {
        result.attr("update")(type.attr(KEY_PROTECTED_NAME_SET));
    }

    return result;
}

void python_protected_access::mark_method(pybind11::handle type, const char *name)
{
    auto name_set = get_name_set(type);
    name_set.add(pybind11::str(name));
    type.attr(KEY_PROTECTED_NAME_SET) = pybind11::frozenset(name_set);
}

void python_protected_access::mark_public(pybind11::handle type, const char *name)
{
    auto name_set = get_name_set(type);
    auto key = pybind11::str(name);

    if(name_set.contains(key))
    {
        name_set.attr("discard")(key);
    }

    type.attr(KEY_PROTECTED_NAME_SET) = pybind11::frozenset(name_set);
}

void python_protected_access::require_access(pybind11::handle instance, const char *name)
{
    auto *runtime_type = Py_TYPE(instance.ptr());
    bool plain = false;

    for(const auto *information : pybind11::detail::all_type_info(runtime_type))
    {
        if(information->type == runtime_type)
        {
            plain = true;
            break;
        }
    }

    if(!plain)
    {
        return;
    }

    auto type = pybind11::reinterpret_borrow<pybind11::object>(reinterpret_cast<PyObject *>(runtime_type));

    if(pybind11::hasattr(type, KEY_PROTECTED_NAME_SET))
    {
        auto name_set = type.attr(KEY_PROTECTED_NAME_SET).cast<pybind11::frozenset>();

        if(name_set.contains(pybind11::str(name)))
        {
            python_error::raise_error(pybind11::handle(PyExc_AttributeError), "unknown_property", {name});
        }
    }
}

pybind11::object python_protected_access::get_attribute(pybind11::object instance, const pybind11::str &name)
{
    auto text = name.cast<std::string>();
    require_access(instance, text.c_str());
    auto *value = PyObject_GenericGetAttr(instance.ptr(), name.ptr());

    if(value == nullptr)
    {
        throw pybind11::error_already_set();
    }

    return pybind11::reinterpret_steal<pybind11::object>(value);
}