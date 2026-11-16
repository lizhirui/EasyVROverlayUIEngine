#include "python_value_binding.h"
#include "python_error.h"
#include "python_rect.h"
#include "easyvrui/common/value.h"
#include "easyvrui/geometry/pose.h"
#include "easyvrui/geometry/quat.h"
#include "easyvrui/geometry/vec3.h"
#include <Python.h>
#include <pybind11/operators.h>
#include <pybind11/stl.h>
#include <cstdint>
#include <limits>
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

easyvrui::color_t python_value_binding::parse_color(py::handle value)
{
    if(py::isinstance<easyvrui::color_t>(value))
    {
        return py::cast<easyvrui::color_t>(value);
    }

    if((!py::isinstance<py::int_>(value)) || py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {"color"});
    }

    return easyvrui::color_t(py::cast<uint32_t>(value));
}

void python_value_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvrui::vec3_t>(module, "vec3")

    .def(py::init([](double x, double y, double z)
    {
        return easyvrui::vec3_t{x, y, z};
    }),
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0)
    .def_readonly("x", &easyvrui::vec3_t::x)
    .def_readonly("y", &easyvrui::vec3_t::y)
    .def_readonly("z", &easyvrui::vec3_t::z)
    .def(py::self == py::self)
    .def(py::self + py::self)
    .def(py::self - py::self)
    .def(py::self * double())

    .def("__rmul__", [](const easyvrui::vec3_t &value, double scalar)
    {
        return value * scalar;
    },
    py::is_operator())
    .def("calculate_dot_product", &easyvrui::vec3_t::calculate_dot_product)
    .def("calculate_cross_product", &easyvrui::vec3_t::calculate_cross_product)
    .def("get_length", &easyvrui::vec3_t::get_length)
    .def("get_normalized", &easyvrui::vec3_t::get_normalized)

    .def("convert_to_tuple", [](const easyvrui::vec3_t &value)
    {
        return py::make_tuple(value.x, value.y, value.z);
    });

    py::class_<easyvrui::quat_t>(module, "quat")

    .def(py::init([](double x, double y, double z, double w)
    {
        return easyvrui::quat_t{x, y, z, w};
    }),
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0, py::arg("w") = 1.0)
    .def_readonly("x", &easyvrui::quat_t::x)
    .def_readonly("y", &easyvrui::quat_t::y)
    .def_readonly("z", &easyvrui::quat_t::z)
    .def_readonly("w", &easyvrui::quat_t::w)
    .def(py::self * py::self)
    .def("get_normalized", &easyvrui::quat_t::get_normalized)
    .def("get_inverse", &easyvrui::quat_t::get_inverse)
    .def("rotate", &easyvrui::quat_t::rotate)
    .def("get_euler_angle_vector", &easyvrui::quat_t::get_euler_angle_vector)
    .def("convert_to_euler", &easyvrui::quat_t::get_euler_angle_vector)
    .def_static("get_axis", &easyvrui::quat_t::get_axis)
    .def_static("create_from_axis_basis", &easyvrui::quat_t::create_from_axis_basis)
    .def_static("create_from_euler", &easyvrui::quat_t::create_from_euler, py::arg("angle_list"))

    .def_static("create_from_euler", [](double x, double y, double z)
    {
        return easyvrui::quat_t::create_from_euler(easyvrui::vec3_t{x, y, z});
    },
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0)
    .def_static("blend", &easyvrui::quat_t::blend)

    .def("interpolate_spherical", [](const easyvrui::quat_t &value, const easyvrui::quat_t &other, double amount)
    {
        return easyvrui::quat_t::blend(value, other, amount);
    });

    py::class_<easyvrui::pose_t>(module, "pose")

    .def(py::init([](const easyvrui::vec3_t &position, const easyvrui::quat_t &rotation)
    {
        return easyvrui::pose_t{position, rotation};
    }),
    py::arg("position") = easyvrui::vec3_t{}, py::arg("rotation") = easyvrui::quat_t{})
    .def_readonly("position", &easyvrui::pose_t::position)
    .def_readonly("rotation", &easyvrui::pose_t::rotation)
    .def(py::self * py::self)
    .def("__matmul__", &easyvrui::pose_t::operator*, py::is_operator())
    .def("get_inverse", &easyvrui::pose_t::get_inverse)
    .def("transform_point", &easyvrui::pose_t::transform_point);
    py::class_<easyvrui::font_t>(module, "font")

    .def(py::init([](const u32string &family, py::handle size, py::handle bold, py::handle italic)
    {
        return easyvrui::font_t{family, get_unsigned_integer(size, "size"), get_boolean(bold), get_boolean(italic)};
    }),
    py::arg("family") = U"Segoe UI", py::arg("size") = py::int_(easyvrui::font_t::DEFAULT_SIZE), py::arg("bold") = py::bool_(false), py::arg("italic") = py::bool_(false))
    .def_readonly("family", &easyvrui::font_t::family)
    .def_readonly("size", &easyvrui::font_t::size)
    .def_readonly("bold", &easyvrui::font_t::bold)
    .def_readonly("italic", &easyvrui::font_t::italic)
    .def(py::self == py::self);
    py::class_<python_rect>(module, "rect")

    .def(py::init([](py::handle left, py::handle top, py::handle width, py::handle height)
    {
        return python_rect(easyvrui::rectangle_t{get_unsigned_integer(left, "left"), get_unsigned_integer(top, "top"), get_unsigned_integer(width, "width"), get_unsigned_integer(height, "height")});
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
    py::class_<easyvrui::color_t>(module, "color").def(py::init(&python_value_binding::parse_color), py::arg("value") = uint32_t{0u})

    .def_property("value", [](const easyvrui::color_t &value)
    {
        return value.value;
    },

    [](easyvrui::color_t &value, py::handle incoming)
    {
        if(!py::isinstance<py::int_>(incoming) || py::isinstance<py::bool_>(incoming))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {"color.value"});
        }

        uint64_t number = static_cast<uint64_t>(PyLong_AsUnsignedLongLong(incoming.ptr()));

        if(PyErr_Occurred())
        {
            throw py::error_already_set();
        }

        if(number > static_cast<uint64_t>(numeric_limits<uint32_t>::max()))
        {
            python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {"color.value (uint32_t)"});
        }

        value.value = static_cast<uint32_t>(number);
    })

    .def_property_readonly("r", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[RED_INDEX];
    })

    .def_property_readonly("g", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[GREEN_INDEX];
    })

    .def_property_readonly("b", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[BLUE_INDEX];
    })

    .def_property_readonly("a", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[ALPHA_INDEX];
    })

    .def_property_readonly("alpha", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[ALPHA_INDEX];
    })

    .def("get_rgba", &easyvrui::color_t::get_rgba)
    .def("get_hex", &easyvrui::color_t::get_hex)

    .def("create_with_alpha", [](const easyvrui::color_t &value, py::handle alpha)
    {
        if((!py::isinstance<py::int_>(alpha)) || py::isinstance<py::bool_>(alpha))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {"alpha"});
        }

        return value.create_with_alpha(alpha.cast<uint8_t>());
    })

    .def_static("parse", &python_value_binding::parse_color)

    .def("__int__", [](const easyvrui::color_t &value)
    {
        return value.value;
    })

    .def("__index__", [](const easyvrui::color_t &value)
    {
        return value.value;
    })

    .def("__str__", &easyvrui::color_t::get_hex)
    .def(py::self == py::self);
}