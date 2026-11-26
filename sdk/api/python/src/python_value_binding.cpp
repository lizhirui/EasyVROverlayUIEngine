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
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace py = pybind11;
using namespace std;

uint64_t python_value_binding::get_unsigned_integer(py::handle value, const char *name)
{
    if((!py::isinstance<py::int_>(value)) || py::isinstance<py::bool_>(value))
    {
        python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {name});
    }

    auto number = static_cast<uint64_t>(PyLong_AsUnsignedLongLong(value.ptr()));

    if(PyErr_Occurred())
    {
        PyErr_Clear();
        python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {name});
    }

    return number;
}

uint32_t python_value_binding::get_color_integer(py::handle value, const char *name)
{
    uint64_t number = get_unsigned_integer(value, name);

    if(number > static_cast<uint64_t>(numeric_limits<uint32_t>::max()))
    {
        python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {name});
    }

    return static_cast<uint32_t>(number);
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

    return easyvrui::color_t(get_color_integer(value, "color"));
}

void python_value_binding::bind_type_list(py::module_ &module)
{
    py::class_<easyvrui::vec3_t>(module, "vec3")

    .def(py::init([](double x, double y, double z)
    {
        return easyvrui::vec3_t{x, y, z};
    }),
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0)
    .def_readwrite("x", &easyvrui::vec3_t::x)
    .def_readwrite("y", &easyvrui::vec3_t::y)
    .def_readwrite("z", &easyvrui::vec3_t::z)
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
    .def_static("is_equal", &easyvrui::vec3_t::is_equal, py::arg("left"), py::arg("right"))
    .def_property_readonly("length", &easyvrui::vec3_t::get_length)
    .def_property_readonly("normalized", &easyvrui::vec3_t::get_normalized);
    py::class_<easyvrui::quat_t>(module, "quat")

    .def(py::init([](double x, double y, double z, double w)
    {
        return easyvrui::quat_t{x, y, z, w};
    }),
    py::arg("x") = 0.0, py::arg("y") = 0.0, py::arg("z") = 0.0, py::arg("w") = 1.0)
    .def_readwrite("x", &easyvrui::quat_t::x)
    .def_readwrite("y", &easyvrui::quat_t::y)
    .def_readwrite("z", &easyvrui::quat_t::z)
    .def_readwrite("w", &easyvrui::quat_t::w)
    .def(py::self * py::self)

    .def_property_readonly("length", [](const easyvrui::quat_t &value)
    {
        return hypot(hypot(value.x, value.y), hypot(value.z, value.w));
    })

    .def_property_readonly("normalized", &easyvrui::quat_t::get_normalized)
    .def_property_readonly("inverse", &easyvrui::quat_t::get_inverse)
    .def_property_readonly("euler", &easyvrui::quat_t::get_euler_angle_vector)
    .def("rotate", &easyvrui::quat_t::rotate)
    .def_static("create_from_axis_angle", &easyvrui::quat_t::get_axis, py::arg("axis"), py::arg("angle"))
    .def_static("create_from_axis_basis", &easyvrui::quat_t::create_from_axis_basis)
    .def_static("create_from_euler", &easyvrui::quat_t::create_from_euler, py::arg("angles"))

    .def("slerp", [](const easyvrui::quat_t &value, const easyvrui::quat_t &target, double amount)
    {
        if(!isfinite(amount))
        {
            python_error::raise_error(py::handle(PyExc_ValueError), "finite_number_required", {"amount"});
        }

        auto first = value.get_normalized();
        auto second = target.get_normalized();
        double cosine = ((first.x * second.x) + (first.y * second.y)) + ((first.z * second.z) + (first.w * second.w));

        if(cosine < 0.0)
        {
            second = {-second.x, -second.y, -second.z, -second.w};
            cosine = -cosine;
        }

        if(amount == 0.0)
        {
            return first;
        }

        if(amount == 1.0)
        {
            return second;
        }

        double angle = acos(clamp(cosine, 0.0, 1.0));
        double denominator = sin(angle);

        if(denominator <= numeric_limits<double>::epsilon())
        {
            return easyvrui::quat_t::blend(first, second, amount);
        }

        double a = sin((1.0 - amount) * angle) / denominator;
        double b = sin(amount * angle) / denominator;
        return easyvrui::quat_t{(a * first.x) + (b * second.x), (a * first.y) + (b * second.y), (a * first.z) + (b * second.z), (a * first.w) + (b * second.w)}.get_normalized();
    },
    py::arg("target"), py::arg("amount"))
    .def("blend", &easyvrui::quat_t::blend, py::arg("target"), py::arg("amount"));
    py::class_<easyvrui::pose_t>(module, "pose")

    .def(py::init([](const easyvrui::vec3_t &position, const easyvrui::quat_t &rotation)
    {
        return easyvrui::pose_t{position, rotation};
    }),
    py::arg("position") = easyvrui::vec3_t{}, py::arg("rotation") = easyvrui::quat_t{})
    .def_readwrite("position", &easyvrui::pose_t::position)
    .def_readwrite("rotation", &easyvrui::pose_t::rotation)
    .def(py::self * py::self)
    .def("__matmul__", &easyvrui::pose_t::operator*, py::is_operator())
    .def_property_readonly("inverse", &easyvrui::pose_t::get_inverse)

    .def_property_readonly("matrix", [](const easyvrui::pose_t &value)
    {
        auto x = value.rotation.rotate({1.0, 0.0, 0.0});
        auto y = value.rotation.rotate({0.0, 1.0, 0.0});
        auto z = value.rotation.rotate({0.0, 0.0, 1.0});
        return py::make_tuple(py::make_tuple(x.x, y.x, z.x, value.position.x), py::make_tuple(x.y, y.y, z.y, value.position.y), py::make_tuple(x.z, y.z, z.z, value.position.z), py::make_tuple(0.0, 0.0, 0.0, 1.0));
    })

    .def("transform_point", &easyvrui::pose_t::transform_point);
    auto font_type = py::class_<easyvrui::font_t>(module, "font");
    font_type

    .def(py::init([](const u32string &family, py::handle size, py::handle bold, py::handle italic, py::handle underline, py::handle strikethrough)
    {
        return easyvrui::font_t{family, get_unsigned_integer(size, "size"), get_boolean(bold), get_boolean(italic), get_boolean(underline), get_boolean(strikethrough)};
    }),
    py::arg("family") = U"Segoe UI", py::arg("size") = py::int_(easyvrui::font_t::DEFAULT_SIZE), py::arg("bold") = py::bool_(false), py::arg("italic") = py::bool_(false), py::arg("underline") = py::bool_(false), py::arg("strikethrough") = py::bool_(false))
    .def_readwrite("family", &easyvrui::font_t::family)

    .def_property("size", [](const easyvrui::font_t &value)
    {
        return value.size;
    },

    [](easyvrui::font_t &value, py::handle size)
    {
        value.size = get_unsigned_integer(size, "size");
    })

    .def_property("bold", [](const easyvrui::font_t &value)
    {
        return value.bold;
    },

    [](easyvrui::font_t &value, py::handle bold)
    {
        value.bold = get_boolean(bold);
    })

    .def_property("italic", [](const easyvrui::font_t &value)
    {
        return value.italic;
    },

    [](easyvrui::font_t &value, py::handle italic)
    {
        value.italic = get_boolean(italic);
    })

    .def_property("underline", [](const easyvrui::font_t &value)
    {
        return value.underline;
    },

    [](easyvrui::font_t &value, py::handle underline)
    {
        value.underline = get_boolean(underline);
    })

    .def_property("strikethrough", [](const easyvrui::font_t &value)
    {
        return value.strikethrough;
    },

    [](easyvrui::font_t &value, py::handle strikethrough)
    {
        value.strikethrough = get_boolean(strikethrough);
    })

    .def(py::self == py::self);
    font_type.attr("DEFAULT_SIZE") = py::int_(easyvrui::font_t::DEFAULT_SIZE);
    py::class_<easyvrui::rich_text_font_t>(module, "rich_text_font")
    .def(py::init<optional<u32string>, optional<uint64_t>, optional<bool>, optional<bool>, optional<bool>, optional<bool>>(), py::arg("family") = py::none(), py::arg("size") = py::none(), py::arg("bold") = py::none(), py::arg("italic") = py::none(), py::arg("underline") = py::none(), py::arg("strikethrough") = py::none())
    .def_readwrite("family", &easyvrui::rich_text_font_t::family)
    .def_readwrite("size", &easyvrui::rich_text_font_t::size)
    .def_readwrite("bold", &easyvrui::rich_text_font_t::bold)
    .def_readwrite("italic", &easyvrui::rich_text_font_t::italic)
    .def_readwrite("underline", &easyvrui::rich_text_font_t::underline)
    .def_readwrite("strikethrough", &easyvrui::rich_text_font_t::strikethrough)
    .def(py::self == py::self);
    py::class_<easyvrui::rich_text_t>(module, "rich_text").def(py::init<u32string, optional<uint32_t>, optional<uint32_t>, easyvrui::rich_text_font_t>(), py::arg("text") = U"", py::arg("foreground_color") = py::none(), py::arg("background_color") = py::none(), py::arg("font") = easyvrui::rich_text_font_t{}).def_readwrite("text", &easyvrui::rich_text_t::text).def_readwrite("foreground_color", &easyvrui::rich_text_t::foreground_color).def_readwrite("background_color", &easyvrui::rich_text_t::background_color).def_readwrite("font", &easyvrui::rich_text_t::font).def(py::self == py::self);
    py::class_<python_rect>(module, "rect", py::dynamic_attr())

    .def("__setattr__", [](py::object self, const py::str &name, py::object value)
    {
        string field = name.cast<string>();

        if((Py_TYPE(self.ptr()) == reinterpret_cast<PyTypeObject *>(py::type::of<python_rect>().ptr())) && (((field != "left") && (field != "top")) && (((field != "width") && (field != "height")) && (field != "_native_rect_owner"))))
        {
            python_error::raise_error(py::handle(PyExc_AttributeError), "property_type_mismatch", {field});
        }

        if(PyObject_GenericSetAttr(self.ptr(), name.ptr(), value.ptr()) != 0)
        {
            throw py::error_already_set();
        }
    })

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
        value.value = get_color_integer(incoming, "color.value");
    })

    .def_property("r", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[RED_INDEX];
    },

    [](easyvrui::color_t &value, py::handle channel)
    {
        uint64_t part = get_unsigned_integer(channel, "color.r");

        if(part > static_cast<uint64_t>(numeric_limits<uint8_t>::max()))
        {
            python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {"color.r"});
        }

        static constexpr uint32_t SHIFT = 24u;
        static constexpr uint32_t MASK = uint32_t{0xffu} << SHIFT;
        value.value = (value.value & ~MASK) | (static_cast<uint32_t>(part) << SHIFT);
    })

    .def_property("g", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[GREEN_INDEX];
    },

    [](easyvrui::color_t &value, py::handle channel)
    {
        uint64_t part = get_unsigned_integer(channel, "color.g");

        if(part > static_cast<uint64_t>(numeric_limits<uint8_t>::max()))
        {
            python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {"color.g"});
        }

        static constexpr uint32_t SHIFT = 16u;
        static constexpr uint32_t MASK = uint32_t{0xffu} << SHIFT;
        value.value = (value.value & ~MASK) | (static_cast<uint32_t>(part) << SHIFT);
    })

    .def_property("b", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[BLUE_INDEX];
    },

    [](easyvrui::color_t &value, py::handle channel)
    {
        uint64_t part = get_unsigned_integer(channel, "color.b");

        if(part > static_cast<uint64_t>(numeric_limits<uint8_t>::max()))
        {
            python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {"color.b"});
        }

        static constexpr uint32_t SHIFT = 8u;
        static constexpr uint32_t MASK = uint32_t{0xffu} << SHIFT;
        value.value = (value.value & ~MASK) | (static_cast<uint32_t>(part) << SHIFT);
    })

    .def_property("a", [](const easyvrui::color_t &value)
    {
        return value.get_rgba()[ALPHA_INDEX];
    },

    [](easyvrui::color_t &value, py::handle channel)
    {
        uint64_t part = get_unsigned_integer(channel, "color.a");

        if(part > static_cast<uint64_t>(numeric_limits<uint8_t>::max()))
        {
            python_error::raise_error(py::handle(PyExc_OverflowError), "unsigned_integer_required", {"color.a"});
        }

        static constexpr uint32_t SHIFT = 0u;
        static constexpr uint32_t MASK = uint32_t{0xffu} << SHIFT;
        value.value = (value.value & ~MASK) | (static_cast<uint32_t>(part) << SHIFT);
    })

    .def_property_readonly("rgba", &easyvrui::color_t::get_rgba)
    .def_property_readonly("hex_string", &easyvrui::color_t::get_hex)

    .def_static("create_from_rgba", [](uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
    {
        static constexpr uint32_t RED_SHIFT = 24u;
        static constexpr uint32_t GREEN_SHIFT = 16u;
        static constexpr uint32_t BLUE_SHIFT = 8u;
        return easyvrui::color_t(((static_cast<uint32_t>(red) << RED_SHIFT) | (static_cast<uint32_t>(green) << GREEN_SHIFT)) | ((static_cast<uint32_t>(blue) << BLUE_SHIFT) | static_cast<uint32_t>(alpha)));
    },
    py::arg("r"), py::arg("g"), py::arg("b"), py::arg("a") = uint8_t{0xffu})

    .def_static("create_from_hex", [](string_view text)
    {
        static constexpr size_t CHANNEL_HEX_LENGTH = 8u;
        static constexpr int32_t HEX_BASE = 16;

        if(text.starts_with("0x") || text.starts_with("0X"))
        {
            text.remove_prefix(2u);
        }

        uint32_t result = 0u;
        auto parsed = from_chars(text.data(), text.data() + text.size(), result, HEX_BASE);

        if((text.size() != CHANNEL_HEX_LENGTH) || ((parsed.ec != errc{}) || (parsed.ptr != (text.data() + text.size()))))
        {
            python_error::raise_error(py::handle(PyExc_ValueError), "property_type_mismatch", {"color.hex_string"});
        }

        return easyvrui::color_t(result);
    },
    py::arg("text"))

    .def("create_with_alpha", [](const easyvrui::color_t &value, py::handle alpha)
    {
        if((!py::isinstance<py::int_>(alpha)) || py::isinstance<py::bool_>(alpha))
        {
            python_error::raise_error(py::handle(PyExc_TypeError), "unsigned_integer_required", {"alpha"});
        }

        return value.create_with_alpha(alpha.cast<uint8_t>());
    })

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