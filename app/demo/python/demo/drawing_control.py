from easyvr.control.control import control
from easyvr.render.drawing_fill_rule import drawing_fill_rule
from easyvr.render.drawing_image import drawing_image
from easyvr.render.drawing_path import drawing_path

class drawing_control(control):
    _background_color = 0x182B42FF
    _border_color = 0x6387A8FF
    _ellipse_fill_color = 0x42A5F5FF
    _ellipse_outline_color = 0xB6E0FFFF
    _circle_fill_color = 0x76D7A6FF
    _circle_outline_color = 0xE5FFF1FF
    _path_fill_color = 0xF4B95FFF
    _path_outline_color = 0xFFE4B5FF
    _inset = 2
    _corner_radius = 12
    _ellipse_center = (42, 36)
    _ellipse_radius_pair = (28, 18)
    _circle_center = (108, 36)
    _circle_radius = 18
    _image_origin = (150, 12)
    _image_extent = 48
    _image_opacity = 0.85
    _image_width = 2
    _image_height = 2
    _image_pixel_data = bytes([255, 96, 64, 255, 64, 220, 144, 255, 80, 128, 255, 255, 255, 220, 96, 128])
    _path_start = (238, 55)
    _path_line_end = (218, 24)
    _path_quadratic_control = (246, 4)
    _path_quadratic_end = (275, 24)
    _path_cubic_first_control = (290, 8)
    _path_cubic_second_control = (316, 32)
    _path_cubic_end = (292, 55)
    _path_arc_radius_pair = (30, 18)
    _path_arc_rotation = 5.0

    def __init__(self, name):
        super().__init__(name)
        self._image = drawing_image(self._image_width, self._image_height, self._image_pixel_data)

    def render(self, context):
        super().render(context)
        left, top, width, height = context.get_rectangle(self)
        context.push_clip((left, top, width, height))
        rectangle = (left + self._inset, top + self._inset, max(0, width - (self._inset * 2)), max(0, height - (self._inset * 2)),)
        context.fill_rounded_rectangle(rectangle, self._corner_radius, self._corner_radius, self._background_color)
        context.outline_rounded_rectangle(rectangle, self._corner_radius, self._corner_radius, self._border_color)
        context.fill_ellipse(left + self._ellipse_center[0], top + self._ellipse_center[1], self._ellipse_radius_pair[0], self._ellipse_radius_pair[1], self._ellipse_fill_color,)
        context.outline_ellipse(left + self._ellipse_center[0], top + self._ellipse_center[1], self._ellipse_radius_pair[0], self._ellipse_radius_pair[1], self._ellipse_outline_color,)
        context.fill_circle(left + self._circle_center[0], top + self._circle_center[1], self._circle_radius, self._circle_fill_color,)
        context.draw_circle(left + self._circle_center[0], top + self._circle_center[1], self._circle_radius, self._circle_outline_color,)
        context.draw_image(self._image, (left + self._image_origin[0], top + self._image_origin[1], self._image_extent, self._image_extent,), opacity = self._image_opacity,)
        path = drawing_path()
        path.set_fill_rule(drawing_fill_rule.even_odd)
        path.move_to(left + self._path_start[0], top + self._path_start[1])
        path.line_to(left + self._path_line_end[0], top + self._path_line_end[1])
        path.quadratic_to(left + self._path_quadratic_control[0], top + self._path_quadratic_control[1], left + self._path_quadratic_end[0], top + self._path_quadratic_end[1],)
        path.cubic_to(left + self._path_cubic_first_control[0], top + self._path_cubic_first_control[1], left + self._path_cubic_second_control[0], top + self._path_cubic_second_control[1], left + self._path_cubic_end[0], top + self._path_cubic_end[1],)
        path.arc_to(left + self._path_start[0], top + self._path_start[1], self._path_arc_radius_pair[0], self._path_arc_radius_pair[1], rotation_degree = self._path_arc_rotation, clockwise = True, large_arc = False,).close()
        context.fill_path(path, self._path_fill_color)
        context.outline_path(path, self._path_outline_color)
        context.pop_clip()