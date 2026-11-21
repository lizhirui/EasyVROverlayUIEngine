#pragma once

#include <pybind11/pybind11.h>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace easyvrui
{
    class control;
}

class python_collection_binding
{
    private:
        friend class python_live_collection_binding;
        class collection_binding;

        static std::size_t get_index(pybind11::ssize_t index, std::size_t count, bool inserting = false);
        static bool get_python_dictionary_visited(PyObject *self, traverseproc callback);
        static int32_t visit_trampoline(const std::shared_ptr<easyvrui::control> &item, void *state);

    public:
        static void configure_gc_type(PyHeapTypeObject *type);
        static int traverse_control_owner(PyObject *self, visitproc visit, void *argument);
        static int traverse_owner(PyObject *self, visitproc visit, void *argument);
        static int clear_owner(PyObject *self);
        static pybind11::object get_reference(pybind11::handle owner, pybind11::object collection);
        static void bind_type_list(pybind11::module_ &module);
};