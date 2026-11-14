#include "python_render_context.h"
#include "drawing_image.h"
#include "drawing_path.h"
#include "easyvr/common/error.h"
#include "easyvr/common/value.h"
#include "easyvr/control/text_control.h"
#include "easyvr/render/render_style.h"
#include <pybind11/stl.h>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

using namespace std;

easyvr::render_context &python_render_context::get_context() const
{
    easyvr::REQUIRE(context != nullptr, easyvr::error_key_t::object_disposed);
    return *context;
}

easyvr::render_rectangle_t python_render_context::get_rectangle_value(pybind11::handle value)
{
    auto rectangle = value.cast<array<double, 4u>>();
    return {rectangle[0u], rectangle[1u], rectangle[2u], rectangle[3u]};
}

python_render_context::python_render_context(easyvr::render_context &context, const easyvr::control &owner) : context(&context), owner(&owner)
{
}

easyvr::render_context &python_render_context::get_native_context(const easyvr::control &expected_owner) const
{
    easyvr::REQUIRE(owner == &expected_owner, easyvr::error_key_t::operation_failed, "Render context belongs to another control");
    return get_context();
}

void python_render_context::close_context()
{
    context = nullptr;
    owner = nullptr;
}

void python_render_context::bind_type(pybind11::module_ &module)
{
    pybind11::class_<python_render_context, shared_ptr<python_render_context>>(module, "drawing_context")

    .def_property_readonly("rectangle", [](const python_render_context &self)
    {
        auto rectangle = self.get_context().get_rectangle(*self.owner);
        return pybind11::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    })

    .def("get_rectangle", [](const python_render_context &self, const easyvr::control &owner)
    {
        auto rectangle = self.get_context().get_rectangle(owner);
        return pybind11::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    })

    .def_property_readonly("owner", [](const python_render_context &self)
    {
        self.get_context();
        return self.owner;
    },
    pybind11::return_value_policy::reference_internal)

    .def("fill", [](python_render_context &self, pybind11::object rectangle, uint32_t color)
    {
        self.get_context().fill(get_rectangle_value(rectangle), color);
    })

    .def("outline", [](python_render_context &self, pybind11::object rectangle, uint32_t color, double thickness)
    {
        self.get_context().outline(get_rectangle_value(rectangle), color, thickness);
    },
    pybind11::arg("rectangle"), pybind11::arg("value"), pybind11::arg("thickness") = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("fill_ellipse", [](python_render_context &self, double center_x, double center_y, double radius_x, double radius_y, uint32_t color)
    {
        self.get_context().fill_ellipse(center_x, center_y, radius_x, radius_y, color);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"))

    .def("outline_ellipse", [](python_render_context &self, double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness)
    {
        self.get_context().outline_ellipse(center_x, center_y, radius_x, radius_y, color, thickness);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"), pybind11::arg("thickness") = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("fill_circle", [](python_render_context &self, double center_x, double center_y, double radius, uint32_t color)
    {
        self.get_context().fill_circle(center_x, center_y, radius, color);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius"), pybind11::arg("color"))

    .def("draw_circle", [](python_render_context &self, double center_x, double center_y, double radius, uint32_t color, double thickness)
    {
        self.get_context().draw_circle(center_x, center_y, radius, color, thickness);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius"), pybind11::arg("color"), pybind11::arg("thickness") = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("fill_rounded_rectangle", [](python_render_context &self, pybind11::object rectangle, double radius_x, double radius_y, uint32_t color)
    {
        self.get_context().fill_rounded_rectangle(get_rectangle_value(rectangle), radius_x, radius_y, color);
    },
    pybind11::arg("rectangle"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"))

    .def("outline_rounded_rectangle", [](python_render_context &self, pybind11::object rectangle, double radius_x, double radius_y, uint32_t color, double thickness)
    {
        self.get_context().outline_rounded_rectangle(get_rectangle_value(rectangle), radius_x, radius_y, color, thickness);
    },
    pybind11::arg("rectangle"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"), pybind11::arg("thickness") = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("draw_image", [](python_render_context &self, const drawing_image &image, pybind11::object rectangle, double opacity)
    {
        self.get_context().draw_image(image, get_rectangle_value(rectangle), opacity);
    },
    pybind11::arg("image"), pybind11::arg("rectangle"), pybind11::arg("opacity") = 1.0)

    .def("fill_path", [](python_render_context &self, const drawing_path &path, uint32_t color)
    {
        self.get_context().fill_path(path, color);
    },
    pybind11::arg("path"), pybind11::arg("color"))

    .def("outline_path", [](python_render_context &self, const drawing_path &path, uint32_t color, double thickness)
    {
        self.get_context().outline_path(path, color, thickness);
    },
    pybind11::arg("path"), pybind11::arg("color"), pybind11::arg("thickness") = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("draw_line", [](python_render_context &self, double x1, double y1, double x2, double y2, uint32_t color, double thickness)
    {
        self.get_context().draw_line(x1, y1, x2, y2, color, thickness);
    },
    pybind11::arg("x1"), pybind11::arg("y1"), pybind11::arg("x2"), pybind11::arg("y2"), pybind11::arg("value"), pybind11::arg("thickness") = easyvr::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("draw_text", [](python_render_context &self, const u32string &text, const easyvr::font_t &font, pybind11::object rectangle, uint32_t color, bool center)
    {
        self.get_context().draw_text(text, font, get_rectangle_value(rectangle), color, center);
    },
    pybind11::arg("text"), pybind11::arg("style"), pybind11::arg("rectangle"), pybind11::arg("value"), pybind11::arg("center") = false)

    .def("measure", [](python_render_context &self, const u32string &text, const easyvr::font_t &font)
    {
        return self.get_context().measure(text, font);
    })

    .def("push_clip", [](python_render_context &self, pybind11::object rectangle)
    {
        self.get_context().push_clip(get_rectangle_value(rectangle));
    })

    .def("pop_clip", [](python_render_context &self)
    {
        self.get_context().pop_clip();
    })

    .def("get_inset_rectangle", [](python_render_context &self, double padding, pybind11::object right_padding)
    {
        auto rectangle = self.get_context().get_inset_rectangle(*self.owner, padding, right_padding.is_none() ? padding : right_padding.cast<double>());
        return pybind11::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    },
    pybind11::arg("padding"), pybind11::arg("right_padding") = pybind11::none())

    .def("draw_control", [](python_render_context &self, const easyvr::control &owner, bool highlight)
    {
        self.get_context().draw_control(owner, highlight);
    },
    pybind11::arg("owner"), pybind11::arg("highlight") = true)

    .def("get_foreground", [](python_render_context &self, const easyvr::text_control &owner)
    {
        return self.get_context().get_foreground(owner);
    });
}