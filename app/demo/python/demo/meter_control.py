from math import isfinite
from easyvrui.common.error import create_language_error
from easyvrui.common.font import font
from easyvrui.control.control import control

class meter_control(control):
    DEFAULT_VALUE = 0.5
    BAR_INSET = 6
    KEY_STEP = 0.05
    PERCENT_FACTOR = 100
    BAR_COLOR = 0x316B9AFF
    TEXT_COLOR = 0xFFFFFFFF

    def __init__(self, name):
        super().__init__(name)
        self._value = self.DEFAULT_VALUE
        self._font = font()
        self._render_rectangle = (0, 0, 0, 0)
        self._active_pointer_set = set()

    def get_value(self):
        return self._value

    def set_value(self, value):
        if (type(value) is not int) and (type(value) is not float):
            raise create_language_error(TypeError, "number_required", "value")

        if not isfinite(value):
            raise create_language_error(ValueError, "finite_number_required", "value")

        normalized = min(1.0, max(0.0, float(value)))

        if normalized != self._value:
            self._value = normalized
            self.invalidate()

    value = property(get_value, set_value)

    def is_focusable(self):
        return True

    def render(self, context):
        super().render(context)
        left, top, width, height = context.get_rectangle(self)
        self._render_rectangle = (left, top, width, height)
        filled_width = max(0, width - (self.BAR_INSET * 2)) * self.value
        context.fill((left + self.BAR_INSET, top + self.BAR_INSET, filled_width, max(0, height - (self.BAR_INSET * 2)),), self.BAR_COLOR,)
        context.draw_text("Native custom control: %d%%" % round(self.value * self.PERCENT_FACTOR), self._font, (left, top, width, height), self.TEXT_COLOR, center = True,)

    def _get_pointer_value(self, event):
        left, _, width, _ = self._render_rectangle

        if width <= 0:
            left = self.rect.left
            width = self.rect.width

        if "left" in event.data:
            coordinate = event.data["left"] - left
        else:
            coordinate = event.data.get("x", 0)

        return (coordinate - self.BAR_INSET) / max(1, width - (self.BAR_INSET * 2))

    def process_input(self, event):
        super().process_input(event)
        pointer = event.data.get("pointer", "")

        if event.name == "pointer_down":
            self._active_pointer_set.add(pointer)
            self.value = self._get_pointer_value(event)
            event.data["handled"] = True
        elif (event.name == "pointer_move") and (pointer in self._active_pointer_set):
            self.value = self._get_pointer_value(event)
            event.data["handled"] = True
        elif event.name == "pointer_up":
            self._active_pointer_set.discard(pointer)
        elif (event.name == "key_down") and (event.data.get("key") in ("Left", "Right")):
            self.value = self.value + ((-self.KEY_STEP) if (event.data["key"] == "Left") else self.KEY_STEP)
            event.data["handled"] = True