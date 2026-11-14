from weakref import WeakKeyDictionary, ref
from easyvr.common.error import create_language_error
from easyvr.geometry.vec3 import vec3
from easyvr.control.window import startup_position, window
from demo.translator_window import translator_window
from demo.configuration_window import configuration_window
from demo.screen_window import screen_window

class demo_scene:
    def __init__(self):
        self.counter = 0
        self._screen_window_count = 0
        self._duplicate_count_map = WeakKeyDictionary()
        self._dialog_map = WeakKeyDictionary()
        self._screen_window_map = WeakKeyDictionary()

    def create_window(self, frame = "world", position = None):
        number = self.counter + 1
        window_instance = None

        try:
            window_instance = translator_window("translator")
            window_instance.title = "Translator %02d" % number
            window_instance.control_list["combobox_frame"].selected_index = (["world", "left", "right", "head", "body"].index(frame) if isinstance(frame, str) else 0)
            window_instance.reference_object = frame

            if (position is not None) and (frame in ("left", "right")):
                window_instance.startup_position = startup_position.none

            window_instance.position = (position if (position is not None) else vec3((-0.45) + ((number % 3) * 0.35), 0.05, -0.15))
            scene_reference = ref(self)
            window_reference = ref(window_instance)

            def button_dialog_click(event):
                scene = scene_reference()
                owner = window_reference()

                if (scene is not None) and (owner is not None):
                    scene.show_configuration_dialog(owner)

            def button_duplicate_click(event):
                scene = scene_reference()
                owner = window_reference()

                if (scene is not None) and (owner is not None):
                    scene.duplicate_window(owner)

            def button_screen_viewer_click(event):
                scene = scene_reference()
                owner = window_reference()

                if (scene is not None) and (owner is not None):
                    scene.show_screen_window(owner)

            def window_instance_closed(event):
                scene = scene_reference()
                owner = window_reference()

                if (scene is not None) and (owner is not None):
                    scene.close_screen_window(owner)

            window_instance.control_list["button_dialog"].on_click += button_dialog_click
            window_instance.control_list["button_duplicate"].on_click += button_duplicate_click
            window_instance.get_screen_viewer_button().on_click += button_screen_viewer_click
            file = window_instance.menu.item_list["menu_file"].submenu
            file["menu_new"].on_click += button_duplicate_click
            file["menu_settings"].on_click += button_dialog_click
            file["menu_screen"].on_click += button_screen_viewer_click
            window_instance.on_closed += window_instance_closed
            window_instance.show()
        except Exception:
            if window_instance is not None:
                try:
                    window_instance.dispose()
                except Exception:
                    pass

            raise

        self.counter = number
        return window_instance

    def duplicate_window(self, source):
        if not isinstance(source, window):
            raise create_language_error(TypeError, "window_source_required")

        if source.get_world_transform() is None:
            return None

        count = self._duplicate_count_map.get(source, 0) + 1
        self._duplicate_count_map[source] = count
        window_instance = None

        try:
            gap = source.physical_width + 0.08
            window_instance = self.create_window(source, vec3(gap * count, 0, 0.02))
            window_instance.reparent("world", keep_world = True)
        except Exception:
            if window_instance is not None:
                try:
                    window_instance.dispose()
                except Exception:
                    pass

            if count == 1:
                self._duplicate_count_map.pop(source, None)
            else:
                self._duplicate_count_map[source] = count - 1

            raise

        return window_instance

    def show_configuration_dialog(self, owner):
        existing_reference = self._dialog_map.get(owner)
        existing = existing_reference() if (existing_reference is not None) else None

        if (existing is not None) and (not existing.closed):
            return existing

        window_dialog = configuration_window("configuration")
        window_dialog.reference_object = owner
        window_dialog.position = vec3(0, 0.04, 0.06)
        self._dialog_map[owner] = ref(window_dialog)
        scene_reference = ref(self)
        owner_reference = ref(owner)

        def window_dialog_finished(event):
            scene = scene_reference()
            window_owner = owner_reference()

            if (scene is not None) and (window_owner is not None):
                scene._dialog_map.pop(window_owner, None)

        window_dialog.on_dialog_finished += window_dialog_finished

        try:
            window_dialog.show_dialog(owner)
        except Exception:
            self._dialog_map.pop(owner, None)

            try:
                window_dialog.dispose()
            except Exception:
                pass

            raise

        return window_dialog

    def remove_screen_window(self, owner, viewer_reference):
        viewer_list = self._screen_window_map.get(owner)

        if viewer_list is None:
            return

        retained_list = []

        for entry in viewer_list:
            viewer = entry()

            if ((entry is not viewer_reference) and (viewer is not None)) and (not viewer.closed):
                retained_list.append(entry)

        if retained_list:
            self._screen_window_map[owner] = retained_list
        else:
            self._screen_window_map.pop(owner, None)

    def show_screen_window(self, owner):
        self._screen_window_count += 1
        number = f"{self._screen_window_count:02d}"
        viewer = screen_window("screen_window_" + number)
        viewer_reference = ref(viewer)
        scene_reference = ref(self)
        owner_reference = ref(owner)

        def screen_window_closed(event):
            scene = scene_reference()
            window_owner = owner_reference()

            if (scene is not None) and (window_owner is not None):
                scene.remove_screen_window(window_owner, viewer_reference)

        try:
            viewer.startup_position = startup_position.none
            viewer.title = "Screen viewer " + number
            owner_pose = owner.get_world_transform()
            viewer.physical_scale = owner.physical_scale
            viewer.position = vec3(0.55, 0, 0.05)

            if owner_pose is not None:
                viewer.reference_object = owner
                viewer.reparent("world", keep_world = True)

            self.remove_screen_window(owner, viewer_reference)
            self._screen_window_map.setdefault(owner, []).append(viewer_reference)
            viewer.on_closed += screen_window_closed
            viewer.show()
            viewer.activate()
        except Exception:
            self.remove_screen_window(owner, viewer_reference)

            try:
                viewer.dispose()
            except Exception:
                pass

            raise

        return viewer

    def close_screen_window(self, owner):
        viewer_list = self._screen_window_map.pop(owner, [])

        for entry in viewer_list:
            viewer = entry()

            if (viewer is not None) and (not viewer.closed):
                viewer.close()