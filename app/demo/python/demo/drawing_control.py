from easyvrui.control.control import control
from easyvrui.render.drawing_fill_rule import drawing_fill_rule
from easyvrui.render.drawing_image import drawing_image
from easyvrui.render.drawing_path import drawing_path

class drawing_control(control):
    BACKGROUND_COLOR = 0x182B42FF
    BORDER_COLOR = 0x6387A8FF
    ELLIPSE_FILL_COLOR = 0x42A5F5FF
    ELLIPSE_OUTLINE_COLOR = 0xB6E0FFFF
    CIRCLE_FILL_COLOR = 0x76D7A6FF
    CIRCLE_OUTLINE_COLOR = 0xE5FFF1FF
    PATH_FILL_COLOR = 0xF4B95FFF
    PATH_OUTLINE_COLOR = 0xFFE4B5FF
    INSET = 2
    CORNER_RADIUS = 12
    ELLIPSE_CENTER = (42, 36)
    ELLIPSE_RADIUS_PAIR = (28, 18)
    CIRCLE_CENTER = (108, 36)
    CIRCLE_RADIUS = 18
    IMAGE_ORIGIN = (150, 12)
    IMAGE_EXTENT = 48
    IMAGE_OPACITY = 0.85
    IMAGE_WIDTH = 2
    IMAGE_HEIGHT = 2
    IMAGE_PIXEL_DATA = bytes([255, 96, 64, 255, 64, 220, 144, 255, 80, 128, 255, 255, 255, 220, 96, 128])
    PATH_START = (238, 55)
    PATH_LINE_END = (218, 24)
    PATH_QUADRATIC_CONTROL = (246, 4)
    PATH_QUADRATIC_END = (275, 24)
    PATH_CUBIC_FIRST_CONTROL = (290, 8)
    PATH_CUBIC_SECOND_CONTROL = (316, 32)
    PATH_CUBIC_END = (292, 55)
    PATH_ARC_RADIUS_PAIR = (30, 18)
    PATH_ARC_ROTATION = 5.0

    def __init__(self, name):
        super().__init__(name)
        self._image = drawing_image(self.IMAGE_WIDTH, self.IMAGE_HEIGHT, self.IMAGE_PIXEL_DATA)

    def render(self, context):
        super().render(context)
        left, top, width, height = context.get_rectangle(self)
        context.push_clip((left, top, width, height))
        rectangle = (left + self.INSET, top + self.INSET, max(0, width - (self.INSET * 2)), max(0, height - (self.INSET * 2)),)
        context.fill_rounded_rectangle(rectangle, self.CORNER_RADIUS, self.CORNER_RADIUS, self.BACKGROUND_COLOR)
        context.outline_rounded_rectangle(rectangle, self.CORNER_RADIUS, self.CORNER_RADIUS, self.BORDER_COLOR)
        context.fill_ellipse(left + self.ELLIPSE_CENTER[0], top + self.ELLIPSE_CENTER[1], self.ELLIPSE_RADIUS_PAIR[0], self.ELLIPSE_RADIUS_PAIR[1], self.ELLIPSE_FILL_COLOR,)
        context.outline_ellipse(left + self.ELLIPSE_CENTER[0], top + self.ELLIPSE_CENTER[1], self.ELLIPSE_RADIUS_PAIR[0], self.ELLIPSE_RADIUS_PAIR[1], self.ELLIPSE_OUTLINE_COLOR,)
        context.fill_circle(left + self.CIRCLE_CENTER[0], top + self.CIRCLE_CENTER[1], self.CIRCLE_RADIUS, self.CIRCLE_FILL_COLOR,)
        context.draw_circle(left + self.CIRCLE_CENTER[0], top + self.CIRCLE_CENTER[1], self.CIRCLE_RADIUS, self.CIRCLE_OUTLINE_COLOR,)
        context.draw_image(self._image, (left + self.IMAGE_ORIGIN[0], top + self.IMAGE_ORIGIN[1], self.IMAGE_EXTENT, self.IMAGE_EXTENT,), opacity = self.IMAGE_OPACITY,)
        path = drawing_path()
        path.set_fill_rule(drawing_fill_rule.even_odd)
        path.move_to(left + self.PATH_START[0], top + self.PATH_START[1])
        path.line_to(left + self.PATH_LINE_END[0], top + self.PATH_LINE_END[1])
        path.quadratic_to(left + self.PATH_QUADRATIC_CONTROL[0], top + self.PATH_QUADRATIC_CONTROL[1], left + self.PATH_QUADRATIC_END[0], top + self.PATH_QUADRATIC_END[1],)
        path.cubic_to(left + self.PATH_CUBIC_FIRST_CONTROL[0], top + self.PATH_CUBIC_FIRST_CONTROL[1], left + self.PATH_CUBIC_SECOND_CONTROL[0], top + self.PATH_CUBIC_SECOND_CONTROL[1], left + self.PATH_CUBIC_END[0], top + self.PATH_CUBIC_END[1],)
        path.arc_to(left + self.PATH_START[0], top + self.PATH_START[1], self.PATH_ARC_RADIUS_PAIR[0], self.PATH_ARC_RADIUS_PAIR[1], rotation_degree = self.PATH_ARC_ROTATION, clockwise = True, large_arc = False,).close()
        context.fill_path(path, self.PATH_FILL_COLOR)
        context.outline_path(path, self.PATH_OUTLINE_COLOR)
        context.pop_clip()