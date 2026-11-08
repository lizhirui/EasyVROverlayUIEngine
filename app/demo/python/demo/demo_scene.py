from weakref import WeakKeyDictionary
from easyvr.common.error import create_language_error
from easyvr.geometry.vec3 import vec3
from easyvr.control.window import window
from demo.translator_window import translator_window
from demo.configuration_window import configuration_window

class demo_scene:
    def __init__(self):
        self.counter = 0
        self._duplicate_count_map = WeakKeyDictionary()
        self._dialog_map = WeakKeyDictionary()

    def create_window(self, frame = "world", position = None):
        self.counter += 1
        window_instance = translator_window("translator")
        window_instance.title = "Translator %02d" % self.counter
        window_instance.control_list["combobox_frame"].selected_index = (["world", "left", "right", "head", "body"].index(frame) if isinstance(frame, str) else 0)
        window_instance.reference_object = frame
        window_instance.position = (position if (position is not None) else vec3((-0.45) + ((self.counter % 3) * 0.35), 0.05, -0.15))
        window_instance.control_list["button_dialog"].on_click += lambda event: (self.show_configuration_dialog(window_instance))
        window_instance.control_list["button_duplicate"].on_click += lambda event: self.duplicate_window(window_instance)
        window_instance.show()
        return window_instance

    def duplicate_window(self, source):
        if not isinstance(source, window):
            raise create_language_error(TypeError, "window_source_required")

        if source.get_world_transform() is None:
            return None

        count = self._duplicate_count_map.get(source, 0) + 1
        self._duplicate_count_map[source] = count
        gap = source.physical_scale + 0.08
        window_instance = self.create_window(source, vec3(gap * count, 0, 0.02))
        window_instance.reparent("world", keep_world = True)
        return window_instance

    def show_configuration_dialog(self, owner):
        existing = self._dialog_map.get(owner)

        if (existing is not None) and (not existing.closed):
            return existing

        window_dialog = configuration_window("configuration")
        window_dialog.reference_object = owner
        window_dialog.position = vec3(0, 0.04, 0.06)
        self._dialog_map[owner] = window_dialog

        def window_dialog_finished(event):
            self._dialog_map.pop(owner, None)

            if not owner.closed:
                owner.control_list["label_status"].text = "Dialog result: " + str(event.data["result"])

        window_dialog.on_dialog_finished += window_dialog_finished

        try:
            window_dialog.show_dialog(owner)
        except Exception:
            self._dialog_map.pop(owner, None)
            window_dialog.dispose()
            raise

        return window_dialog