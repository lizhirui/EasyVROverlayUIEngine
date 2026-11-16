#include "python_drawing_resource_binding.h"
#include "drawing_image.h"
#include "drawing_path.h"
#include "_internal/drawing_validation.h"
#include "easyvrui/common/text_encoding.h"
#include "easyvrui/localization/error.h"
#include <Python.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

using namespace std;

pybind11::bytes python_drawing_resource_binding::get_image_pixel_data(const drawing_image &image)
{
    const auto &pixel_data = image.get_pixel_data();

    if(pixel_data.size() > static_cast<size_t>(numeric_limits<pybind11::ssize_t>::max()))
    {
        throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::operation_failed);
    }

    return pybind11::bytes(reinterpret_cast<const char *>(pixel_data.data()), pixel_data.size());
}

vector<uint8_t> python_drawing_resource_binding::get_pixel_data(pybind11::handle value, uint64_t width, uint64_t height)
{
    Py_buffer buffer{};

    if(PyObject_GetBuffer(value.ptr(), &buffer, PyBUF_CONTIG_RO) != 0)
    {
        throw pybind11::error_already_set();
    }

    try
    {
        if(((buffer.len < Py_ssize_t{0}) || (buffer.itemsize != Py_ssize_t{1})) || ((buffer.buf == nullptr) || (PyBuffer_IsContiguous(&buffer, 'C') == 0)))
        {
            throw easyvrui::localized_invalid_argument(easyvrui::language_key_t::operation_failed);
        }

        easyvrui::validate_drawing_image(width, height, static_cast<size_t>(buffer.len));
        vector<uint8_t> pixel_data;

        if(buffer.len > Py_ssize_t{0})
        {
            const auto *begin = static_cast<const uint8_t *>(buffer.buf);
            pixel_data.assign(begin, begin + static_cast<size_t>(buffer.len));
        }

        PyBuffer_Release(&buffer);
        return pixel_data;
    }
    catch(...)
    {
        PyBuffer_Release(&buffer);
        throw;
    }
}

void python_drawing_resource_binding::bind_type_list(pybind11::module_ &module)
{
    pybind11::enum_<drawing_fill_rule_t>(module, "drawing_fill_rule").value("even_odd", drawing_fill_rule_t::even_odd).value("non_zero", drawing_fill_rule_t::non_zero);
    pybind11::enum_<drawing_path_operation_t>(module, "drawing_path_operation").value("move", drawing_path_operation_t::move).value("line", drawing_path_operation_t::line).value("quadratic", drawing_path_operation_t::quadratic).value("cubic", drawing_path_operation_t::cubic).value("arc", drawing_path_operation_t::arc).value("close", drawing_path_operation_t::close);
    pybind11::class_<drawing_path_segment_t>(module, "drawing_path_segment")
    .def(pybind11::init<>())
    .def_readwrite("operation", &drawing_path_segment_t::operation)
    .def_readwrite("value_list", &drawing_path_segment_t::value_list)
    .def_readwrite("clockwise", &drawing_path_segment_t::clockwise)
    .def_readwrite("large_arc", &drawing_path_segment_t::large_arc);
    pybind11::class_<drawing_path>(module, "drawing_path")
    .def(pybind11::init<>())
    .def("get_segment_list", &drawing_path::get_segment_list, pybind11::return_value_policy::copy)
    .def("get_fill_rule", &drawing_path::get_fill_rule)
    .def("set_fill_rule", &drawing_path::set_fill_rule, pybind11::arg("fill_rule"))
    .def_property("fill_rule", &drawing_path::get_fill_rule, &drawing_path::set_fill_rule)
    .def("clear", &drawing_path::clear)
    .def("move_to", &drawing_path::move_to, pybind11::arg("x"), pybind11::arg("y"), pybind11::return_value_policy::reference_internal)
    .def("line_to", &drawing_path::line_to, pybind11::arg("x"), pybind11::arg("y"), pybind11::return_value_policy::reference_internal)
    .def("quadratic_to", &drawing_path::quadratic_to, pybind11::arg("control_x"), pybind11::arg("control_y"), pybind11::arg("end_x"), pybind11::arg("end_y"), pybind11::return_value_policy::reference_internal)
    .def("cubic_to", &drawing_path::cubic_to, pybind11::arg("control1_x"), pybind11::arg("control1_y"), pybind11::arg("control2_x"), pybind11::arg("control2_y"), pybind11::arg("end_x"), pybind11::arg("end_y"), pybind11::return_value_policy::reference_internal)
    .def("arc_to", &drawing_path::arc_to, pybind11::arg("end_x"), pybind11::arg("end_y"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("rotation_degree") = 0.0, pybind11::arg("clockwise") = true, pybind11::arg("large_arc") = false, pybind11::return_value_policy::reference_internal)
    .def("close", &drawing_path::close, pybind11::return_value_policy::reference_internal);
    pybind11::class_<drawing_image, shared_ptr<drawing_image>>(module, "drawing_image")

    .def(pybind11::init([](uint64_t width, uint64_t height, pybind11::handle pixel_data)
    {
        return make_shared<drawing_image>(width, height, get_pixel_data(pixel_data, width, height));
    }),
    pybind11::arg("width"), pybind11::arg("height"), pybind11::arg("pixel_data"))

    .def_static("load_file", [](const u32string &path)
    {
        return drawing_image::load_file(filesystem::path(easyvrui::convert_u32str_to_wstr(path)));
    },
    pybind11::arg("path"))
    .def("get_width", &drawing_image::get_width)

    .def_static("load_memory", [](const pybind11::bytes &data)
    {
        string buffer = data;
        return drawing_image::load_memory(span<const uint8_t>(reinterpret_cast<const uint8_t *>(buffer.data()), buffer.size()));
    },
    pybind11::arg("data"))

    .def_static("load_ico", [](const pybind11::bytes &data)
    {
        string buffer = data;
        return drawing_image::load_ico(span<const uint8_t>(reinterpret_cast<const uint8_t *>(buffer.data()), buffer.size()));
    },
    pybind11::arg("data"))

    .def("encode_ico", [](const drawing_image &image)
    {
        auto buffer = image.encode_ico();
        return pybind11::bytes(reinterpret_cast<const char *>(buffer.data()), buffer.size());
    })

    .def("get_height", &drawing_image::get_height)
    .def("get_pixel_data", &get_image_pixel_data)
    .def_property_readonly("width", &drawing_image::get_width)
    .def_property_readonly("height", &drawing_image::get_height)
    .def_property_readonly("pixel_data", &get_image_pixel_data);
}