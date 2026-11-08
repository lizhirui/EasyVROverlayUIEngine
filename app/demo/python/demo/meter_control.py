from math import isfinite
from easyvr.common.error import create_language_error
from easyvr.common.font import font
from easyvr.control.control import control

class meter_control(control):
    def __init__(self, name):
        super().__init__(name)
        self._value = 0.5
        self._font = font()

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
        filled_width = max(0, width - 12) * self.value
        context.fill((left + 6, top + 6, filled_width, height - 12), 0x316B9AFF)
        context.draw_text("Native custom control: %d%%" % round(self.value * 100), self._font, (left, top, width, height), 0xFFFFFFFF, center = True,)

    def process_input(self, event):
        super().process_input(event)

        if (event.name == "pointer_down") or ((event.name == "pointer_move") and event.data.get_property("captured", False)):
            self.value = (event.data["x"] - 6) / max(1, self.rect.width - 12)
            event.data["handled"] = True
        elif (event.name == "key_down") and (event.data.get_property("key") in ("left", "right")):
            self.value = self.value + ((-0.05) if (event.data["key"] == "left") else 0.05)
            event.data["handled"] = True