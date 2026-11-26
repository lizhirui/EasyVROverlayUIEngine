#include "python_render_context.h"
#include "python_requirement.h"
#include "drawing_image.h"
#include "drawing_path.h"
#include "easyvrui/common/error.h"
#include "easyvrui/common/value.h"
#include "easyvrui/control/item_control.h"
#include "easyvrui/control/text_control.h"
#include "easyvrui/control/window.h"
#include "easyvrui/render/render_style.h"
#include <pybind11/stl.h>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

using namespace std;

class python_render_context::inset_rectangle_descriptor
{
    private:
        static pybind11::cpp_function get_static_function()
        {
            return pybind11::cpp_function([](pybind11::object rectangle, double left_padding, double right_padding, double top_padding, double bottom_padding)
            {
                return easyvrui::render_context::get_inset_rectangle(get_rectangle_value(rectangle), left_padding, right_padding, top_padding, bottom_padding);
            },
            pybind11::name("get_inset_rectangle"), pybind11::arg("rectangle"), pybind11::arg("left_padding"), pybind11::arg("right_padding"), pybind11::arg("top_padding") = 0.0, pybind11::arg("bottom_padding") = 0.0);
        }

    public:
        static pybind11::object get_function(pybind11::object instance)
        {
            if(instance.is_none())
            {
                return get_static_function();
            }

            auto member = pybind11::cpp_function([instance](const easyvrui::control &item, double left_padding, double right_padding)
            {
                return instance.cast<python_render_context &>().get_context().get_inset_rectangle(item, left_padding, right_padding);
            },
            pybind11::name("get_inset_rectangle"), pybind11::arg("item"), pybind11::arg("left_padding"), pybind11::arg("right_padding"));

            return pybind11::cpp_function([instance](pybind11::object rectangle, double left_padding, double right_padding, double top_padding, double bottom_padding)
            {
                instance.cast<python_render_context &>().get_context();
                return easyvrui::render_context::get_inset_rectangle(get_rectangle_value(rectangle), left_padding, right_padding, top_padding, bottom_padding);
            },
            pybind11::name("get_inset_rectangle"), pybind11::sibling(member), pybind11::arg("rectangle"), pybind11::arg("left_padding"), pybind11::arg("right_padding"), pybind11::arg("top_padding") = 0.0, pybind11::arg("bottom_padding") = 0.0);
        }
};

easyvrui::render_context &python_render_context::get_context() const
{
    PYTHON_REQUIRE(context != nullptr, easyvrui::error_key_t::object_disposed);
    return *context;
}

easyvrui::render_rectangle_t python_render_context::get_rectangle_value(pybind11::handle value)
{
    if(pybind11::isinstance<easyvrui::render_rectangle_t>(value))
    {
        return value.cast<easyvrui::render_rectangle_t>();
    }

    auto rectangle = value.cast<array<double, 4u>>();
    return {rectangle[0u], rectangle[1u], rectangle[2u], rectangle[3u]};
}

python_render_context::python_render_context(easyvrui::render_context &context, const easyvrui::control &owner) : context(&context), owner(&owner)
{
}

easyvrui::render_context &python_render_context::get_native_context(const easyvrui::control &expected_owner) const
{
    PYTHON_REQUIRE(owner == &expected_owner, easyvrui::error_key_t::operation_failed, "Render context belongs to another control");
    return get_context();
}

void python_render_context::close_context()
{
    context = nullptr;
    owner = nullptr;
}

void python_render_context::bind_type(pybind11::module_ &module)
{
    pybind11::class_<python_render_context, shared_ptr<python_render_context>> type(module, "render_context");
    type

    .def_property_readonly("rectangle", [](const python_render_context &self)
    {
        auto rectangle = self.get_context().get_rectangle(*self.owner);
        return pybind11::make_tuple(rectangle.left, rectangle.top, rectangle.width, rectangle.height);
    })

    .def("get_rectangle", [](const python_render_context &self, const easyvrui::control &item)
    {
        return self.get_context().get_rectangle(item);
    },
    pybind11::arg("item"))

    .def("get_popup_rectangle", [](const python_render_context &self, const easyvrui::item_control &item)
    {
        return self.get_context().get_popup_rectangle(item);
    },
    pybind11::arg("item"))

    .def("is_hovered", [](const python_render_context &self, const easyvrui::control &item)
    {
        return self.get_context().is_hovered(item);
    },
    pybind11::arg("item"))

    .def("is_hovered", [](const python_render_context &self, const easyvrui::control &item, pybind11::object rectangle)
    {
        return self.get_context().is_hovered(item, get_rectangle_value(rectangle));
    },
    pybind11::arg("item"), pybind11::arg("rectangle"))

    .def("is_focused", [](const python_render_context &self, const easyvrui::control &item)
    {
        return self.get_context().is_focused(item);
    },
    pybind11::arg("item"))

    .def("is_blinking", [](const python_render_context &self)
    {
        return self.get_context().is_blinking();
    })

    .def("is_active", [](const python_render_context &self, const easyvrui::window &item)
    {
        return self.get_context().is_active(item);
    },
    pybind11::arg("item"))

    .def("is_blocked", [](const python_render_context &self, const easyvrui::window &item)
    {
        return self.get_context().is_blocked(item);
    },
    pybind11::arg("item"))

    .def("is_close_button_hovered", [](const python_render_context &self, const easyvrui::window &item)
    {
        return self.get_context().is_close_button_hovered(item);
    },
    pybind11::arg("item"))

    .def("get_hovered_item", [](const python_render_context &self, const easyvrui::item_control &item)
    {
        return self.get_context().get_hovered_item(item);
    },
    pybind11::arg("item"))

    .def_property_readonly("owner", [](const python_render_context &self)
    {
        self.get_context();
        return self.owner;
    },
    pybind11::return_value_policy::reference_internal)

    .def("fill", [](python_render_context &self, pybind11::object rectangle, uint32_t color)
    {
        self.get_context().fill(get_rectangle_value(rectangle), color);
    },
    pybind11::arg("rectangle"), pybind11::arg("color"))

    .def("outline", [](python_render_context &self, pybind11::object rectangle, uint32_t color, double thickness)
    {
        self.get_context().outline(get_rectangle_value(rectangle), color, thickness);
    },
    pybind11::arg("rectangle"), pybind11::arg("color"), pybind11::arg("thickness") = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("fill_ellipse", [](python_render_context &self, double center_x, double center_y, double radius_x, double radius_y, uint32_t color)
    {
        self.get_context().fill_ellipse(center_x, center_y, radius_x, radius_y, color);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"))

    .def("outline_ellipse", [](python_render_context &self, double center_x, double center_y, double radius_x, double radius_y, uint32_t color, double thickness)
    {
        self.get_context().outline_ellipse(center_x, center_y, radius_x, radius_y, color, thickness);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"), pybind11::arg("thickness") = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("fill_circle", [](python_render_context &self, double center_x, double center_y, double radius, uint32_t color)
    {
        self.get_context().fill_circle(center_x, center_y, radius, color);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius"), pybind11::arg("color"))

    .def("draw_circle", [](python_render_context &self, double center_x, double center_y, double radius, uint32_t color, double thickness)
    {
        self.get_context().draw_circle(center_x, center_y, radius, color, thickness);
    },
    pybind11::arg("center_x"), pybind11::arg("center_y"), pybind11::arg("radius"), pybind11::arg("color"), pybind11::arg("thickness") = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("fill_rounded_rectangle", [](python_render_context &self, pybind11::object rectangle, double radius_x, double radius_y, uint32_t color)
    {
        self.get_context().fill_rounded_rectangle(get_rectangle_value(rectangle), radius_x, radius_y, color);
    },
    pybind11::arg("rectangle"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"))

    .def("outline_rounded_rectangle", [](python_render_context &self, pybind11::object rectangle, double radius_x, double radius_y, uint32_t color, double thickness)
    {
        self.get_context().outline_rounded_rectangle(get_rectangle_value(rectangle), radius_x, radius_y, color, thickness);
    },
    pybind11::arg("rectangle"), pybind11::arg("radius_x"), pybind11::arg("radius_y"), pybind11::arg("color"), pybind11::arg("thickness") = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("draw_image", [](python_render_context &self, const drawing_image &image, pybind11::object rectangle, double opacity)
    {
        self.get_context().draw_image(image, get_rectangle_value(rectangle), opacity);
    },
    pybind11::arg("image"), pybind11::arg("rectangle"), pybind11::arg("opacity") = 1.0)

    .def("draw_screen", [](python_render_context &self, uint64_t screen_id, pybind11::object rectangle, bool accept_pointer)
    {
        self.get_context().draw_screen(screen_id, get_rectangle_value(rectangle), accept_pointer);
    },
    pybind11::arg("screen_id"), pybind11::arg("rectangle"), pybind11::arg("accept_pointer").noconvert() = false)

    .def("fill_path", [](python_render_context &self, const drawing_path &path, uint32_t color)
    {
        self.get_context().fill_path(path, color);
    },
    pybind11::arg("path"), pybind11::arg("color"))

    .def("outline_path", [](python_render_context &self, const drawing_path &path, uint32_t color, double thickness)
    {
        self.get_context().outline_path(path, color, thickness);
    },
    pybind11::arg("path"), pybind11::arg("color"), pybind11::arg("thickness") = easyvrui::render_style::NORMAL_OUTLINE_THICKNESS)

    .def("draw_line", [](python_render_context &self, double x1, double y1, double x2, double y2, uint32_t color, double thickness)
    {
        self.get_context().draw_line(x1, y1, x2, y2, color, thickness);
    },
    pybind11::arg("x1"), pybind11::arg("y1"), pybind11::arg("x2"), pybind11::arg("y2"), pybind11::arg("color"), pybind11::arg("thickness") = easyvrui::render_style::FOCUSED_OUTLINE_THICKNESS)

    .def("draw_text", [](python_render_context &self, const u32string &value, const easyvrui::font_t &font, pybind11::object rectangle, uint32_t color, bool center)
    {
        self.get_context().draw_text(value, font, get_rectangle_value(rectangle), color, center);
    },
    pybind11::arg("value"), pybind11::arg("font"), pybind11::arg("rectangle"), pybind11::arg("color"), pybind11::arg("center") = false)

    .def("draw_rich_text", [](python_render_context &self, const vector<easyvrui::rich_text_t> &value, const easyvrui::font_t &font, pybind11::object rectangle, uint32_t color, bool multiline, easyvrui::horizontal_alignment_t horizontal, easyvrui::vertical_alignment_t vertical)
    {
        self.get_context().draw_rich_text(value, font, get_rectangle_value(rectangle), color, multiline, horizontal, vertical);
    },
    pybind11::arg("value"), pybind11::arg("font"), pybind11::arg("rectangle"), pybind11::arg("color"), pybind11::arg("multiline") = false, pybind11::arg("horizontal_alignment") = easyvrui::horizontal_alignment_t::left, pybind11::arg("vertical_alignment") = easyvrui::vertical_alignment_t::center)

    .def("measure", [](python_render_context &self, const u32string &text, const easyvrui::font_t &font)
    {
        return self.get_context().measure(text, font);
    },
    pybind11::arg("text"), pybind11::arg("font"))

    .def("push_clip", [](python_render_context &self, pybind11::object rectangle)
    {
        self.get_context().push_clip(get_rectangle_value(rectangle));
    },
    pybind11::arg("rectangle"))

    .def("pop_clip", [](python_render_context &self)
    {
        self.get_context().pop_clip();
    })

    .def("render_control_list", [](python_render_context &self, const easyvrui::window &item)
    {
        self.get_context().render_control_list(item);
    },
    pybind11::arg("item"))

    .def("render_overlay_list", [](python_render_context &self, const easyvrui::window &item)
    {
        self.get_context().render_overlay_list(item);
    },
    pybind11::arg("item"))

    .def("render_control", [](python_render_context &self, const easyvrui::control &item)
    {
        self.get_context().render_control(item);
    },
    pybind11::arg("item"))

    .def("render_control_overlay", [](python_render_context &self, const easyvrui::control &item)
    {
        self.get_context().render_control_overlay(item);
    },
    pybind11::arg("item"))

    .def("draw_control", [](python_render_context &self, const easyvrui::control &item, bool highlight)
    {
        self.get_context().draw_control(item, highlight);
    },
    pybind11::arg("item"), pybind11::arg("highlight") = true)

    .def("get_foreground", [](python_render_context &self, const easyvrui::text_control &item)
    {
        return self.get_context().get_foreground(item);
    },
    pybind11::arg("item"));
    auto internal = module.attr("_internal").cast<pybind11::module_>();
    pybind11::class_<inset_rectangle_descriptor>(internal, "_inset_rectangle_descriptor")

    .def("__get__", [](const inset_rectangle_descriptor &, pybind11::object instance, pybind11::object)
    {
        return inset_rectangle_descriptor::get_function(instance);
    });

    type.attr("get_inset_rectangle") = pybind11::cast(inset_rectangle_descriptor{});
}