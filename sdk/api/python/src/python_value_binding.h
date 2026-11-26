#pragma once

#include "easyvrui/common/color.h"
#include <pybind11/pybind11.h>
#include <cstddef>
#include <cstdint>

class python_value_binding
{
    private:
        static constexpr std::size_t RED_INDEX = 0u;
        static constexpr std::size_t GREEN_INDEX = 1u;
        static constexpr std::size_t BLUE_INDEX = 2u;
        static constexpr std::size_t ALPHA_INDEX = 3u;

        static std::uint64_t get_unsigned_integer(pybind11::handle value, const char *name);
        static std::uint32_t get_color_integer(pybind11::handle value, const char *name);
        static bool get_boolean(pybind11::handle value);
        static easyvrui::color_t parse_color(pybind11::handle value);

    public:
        static void bind_type_list(pybind11::module_ &module);
};