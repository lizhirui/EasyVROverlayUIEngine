#include "python_value_binding.h"
#include "python_error.h"
#include "python_rect.h"
#include "easyvr/common/value.h"
#include "easyvr/geometry/pose.h"
#include "easyvr/geometry/quat.h"
#include "easyvr/geometry/vec3.h"
#include <Python.h>
#include <pybind11/operators.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <string>

namespace py = pybind11;
using namespace std;

uint64_t python_value_binding::get_unsigned_integer(py::handle value, const char *name)
{
    if((!py::isinstance<py::int_>(value)) || py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {name});
    }

    return value.cast<uint64_t>();
}

bool python_value_binding::get_boolean(py::handle value)
{
    if(!py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "property_type_mismatch");
    }

    return value.ptr() == Py_True;
}

easyvr::color_t python_value_binding::parse_color(py::handle value)
{
    if(py::isinstance<easyvr::color_t>(value))
    {
        return py::cast<easyvr::color_t>(value);
    }

    if((!py::isinstance<py::int_>(value)) || py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {"color"});
    }

    return easyvr::color_t(py::cast<uint32_t>(value));
}

void python_value_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvr::vec3_t>(module, "vec3")

    .def(py::init([](double x, double y, double z)
    {
        return easyvr::vec3_t{x, y, z};
    }),
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0)
    .def_readonly("x", &easyvr::vec3_t::x)
    .def_readonly("y", &easyvr::vec3_t::y)
    .def_readonly("z", &easyvr::vec3_t::z)
    .def(py::self == py::self)
    .def(py::self + py::self)
    .def(py::self - py::self)
    .def(py::self * double())

    .def("__rmul__", [](const easyvr::vec3_t &value, double scalar)
    {
        return value * scalar;
    },
    py::is_operator())
    .def("calculate_dot_product", &easyvr::vec3_t::calculate_dot_product)
    .def("calculate_cross_product", &easyvr::vec3_t::calculate_cross_product)
    .def("get_length", &easyvr::vec3_t::get_length)
    .def("get_normalized", &easyvr::vec3_t::get_normalized)

    .def("convert_to_tuple", [](const easyvr::vec3_t &value)
    {
        return py::make_tuple(value.x, value.y, value.z);
    });

    py::class_<easyvr::quat_t>(module, "quat")

    .def(py::init([](double x, double y, double z, double w)
    {
        return easyvr::quat_t{x, y, z, w};
    }),
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0, py::arg("w") = 1.0)
    .def_readonly("x", &easyvr::quat_t::x)
    .def_readonly("y", &easyvr::quat_t::y)
    .def_readonly("z", &easyvr::quat_t::z)
    .def_readonly("w", &easyvr::quat_t::w)
    .def(py::self * py::self)
    .def("get_normalized", &easyvr::quat_t::get_normalized)
    .def("get_inverse", &easyvr::quat_t::get_inverse)
    .def("rotate", &easyvr::quat_t::rotate)
    .def("get_euler_angle_vector", &easyvr::quat_t::get_euler_angle_vector)
    .def("convert_to_euler", &easyvr::quat_t::get_euler_angle_vector)
    .def_static("get_axis", &easyvr::quat_t::get_axis)
    .def_static("create_from_axis_basis", &easyvr::quat_t::create_from_axis_basis)
    .def_static("create_from_euler", &easyvr::quat_t::create_from_euler, py::arg("angle_list"))

    .def_static("create_from_euler", [](double x, double y, double z)
    {
        return easyvr::quat_t::create_from_euler(easyvr::vec3_t{x, y, z});
    },
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0)
    .def_static("blend", &easyvr::quat_t::blend)

    .def("interpolate_spherical", [](const easyvr::quat_t &value, const easyvr::quat_t &other, double amount)
    {
        return easyvr::quat_t::blend(value, other, amount);
    });

    py::class_<easyvr::pose_t>(module, "pose")

    .def(py::init([](const easyvr::vec3_t &position, const easyvr::quat_t &rotation)
    {
        return easyvr::pose_t{position, rotation};
    }),
    py::arg("position") = easyvr::vec3_t{}, py::arg("rotation") = easyvr::quat_t{})
    .def_readonly("position", &easyvr::pose_t::position)
    .def_readonly("rotation", &easyvr::pose_t::rotation)
    .def(py::self * py::self)
    .def("__matmul__", &easyvr::pose_t::operator*, py::is_operator())
    .def("get_inverse", &easyvr::pose_t::get_inverse)
    .def("transform_point", &easyvr::pose_t::transform_point);
    py::class_<easyvr::font_t>(module, "font")

    .def(py::init([](const u32string &family, py::handle size, py::handle bold, py::handle italic)
    {
        return easyvr::font_t{family, get_unsigned_integer(size, "size"), get_boolean(bold), get_boolean(italic)};
    }),
    py::arg("family") = U"Segoe UI", py::arg("size") = py::int_(easyvr::font_t::DEFAULT_SIZE), py::arg("bold") = py::bool_(false), py::arg("italic") = py::bool_(false))
    .def_readonly("family", &easyvr::font_t::family)
    .def_readonly("size", &easyvr::font_t::size)
    .def_readonly("bold", &easyvr::font_t::bold)
    .def_readonly("italic", &easyvr::font_t::italic)
    .def(py::self == py::self);
    py::class_<python_rect>(module, "rect")

    .def(py::init([](py::handle left, py::handle top, py::handle width, py::handle height)
    {
        return python_rect(easyvr::rectangle_t{get_unsigned_integer(left, "left"), get_unsigned_integer(top, "top"), get_unsigned_integer(width, "width"), get_unsigned_integer(height, "height")});
    }),
    py::arg("left") = py::int_(0u), py::arg("top") = py::int_(60u), py::arg("width") = py::int_(160u), py::arg("height") = py::int_(40u))

    .def_property("left", &python_rect::get_left, [](python_rect &value, py::handle coordinate)
    {
        value.set_left(get_unsigned_integer(coordinate, "left"));
    })

    .def_property("top", &python_rect::get_top, [](python_rect &value, py::handle coordinate)
    {
        value.set_top(get_unsigned_integer(coordinate, "top"));
    })

    .def_property("width", &python_rect::get_width, [](python_rect &value, py::handle size)
    {
        value.set_width(get_unsigned_integer(size, "width"));
    })

    .def_property("height", &python_rect::get_height, [](python_rect &value, py::handle size)
    {
        value.set_height(get_unsigned_integer(size, "height"));
    })

    .def("__eq__", [](const python_rect &value, const python_rect &other)
    {
        return value.get_value() == other.get_value();
    },
    py::is_operator());
    py::class_<easyvr::color_t>(module, "color").def(py::init(&python_value_binding::parse_color), py::arg("value") = uint32_t{0u}).def_readonly("value", &easyvr::color_t::value).def_readonly("rgba32", &easyvr::color_t::value)

    .def_property_readonly("r", [](const easyvr::color_t &value)
    {
        return value.get_rgba()[RED_INDEX];
    })

    .def_property_readonly("g", [](const easyvr::color_t &value)
    {
        return value.get_rgba()[GREEN_INDEX];
    })

    .def_property_readonly("b", [](const easyvr::color_t &value)
    {
        return value.get_rgba()[BLUE_INDEX];
    })

    .def_property_readonly("a", [](const easyvr::color_t &value)
    {
        return value.get_rgba()[ALPHA_INDEX];
    })

    .def_property_readonly("alpha", [](const easyvr::color_t &value)
    {
        return value.get_rgba()[ALPHA_INDEX];
    })

    .def("get_rgba", &easyvr::color_t::get_rgba)
    .def("get_hex", &easyvr::color_t::get_hex)

    .def("create_with_alpha", [](const easyvr::color_t &value, py::handle alpha)
    {
        if((!py::isinstance<py::int_>(alpha)) || py::isinstance<py::bool_>(alpha))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {"alpha"});
        }

        return value.create_with_alpha(alpha.cast<uint8_t>());
    })

    .def_static("parse", &python_value_binding::parse_color)

    .def("__int__", [](const easyvr::color_t &value)
    {
        return value.value;
    })

    .def("__index__", [](const easyvr::color_t &value)
    {
        return value.value;
    })

    .def("__str__", &easyvr::color_t::get_hex)
    .def(py::self == py::self);
}