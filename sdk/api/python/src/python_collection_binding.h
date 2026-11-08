#pragma once

#include <pybind11/pybind11.h>
#include <cstddef>

class python_collection_binding
{
    private:
        class collection_binding;

        static std::size_t get_index(pybind11::ssize_t index, std::size_t count, bool inserting = false);

    public:
        static void bind_type_list(pybind11::module_ &module);
};