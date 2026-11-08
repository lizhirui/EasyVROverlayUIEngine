#pragma once

#include <pybind11/pybind11.h>
#include <cstdint>
#include <vector>

class drawing_image;

class python_drawing_resource_binding
{
    private:
        static pybind11::bytes get_image_pixel_data(const drawing_image &image);

    public:
        static std::vector<uint8_t> get_pixel_data(pybind11::handle value, uint64_t width, uint64_t height);
        static void bind_type_list(pybind11::module_ &module);
};