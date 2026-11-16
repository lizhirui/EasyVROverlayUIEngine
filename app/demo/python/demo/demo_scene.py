from weakref import WeakKeyDictionary, ref
from easyvrui import parse_reference_object_type, reference_object, reference_object_type
from easyvrui.common.error import create_language_error
from easyvrui.geometry.pose import pose
from easyvrui.geometry.quat import quat
from easyvrui.geometry.vec3 import vec3
from easyvrui.control.window import startup_position, window
from demo.translator_window import translator_window
from demo.configuration_window import configuration_window
from demo.screen_window import screen_window

class demo_scene:
    RIGHT_ROTATION = vec3(-60.0, -90.0, 10.0)
    RIGHT_PHYSICAL_SCALE = 0.28
    DIALOG_POSITION = vec3(0.0, 0.04, 0.06)
    SCREEN_WINDOW_POSITION = vec3(0.55, 0.0, 0.05)
    DUPLICATE_GAP = 0.08
    DUPLICATE_DEPTH = 0.02

    def __init__(self):
        self.counter = 0
        self._screen_window_count = 0
        self._duplicate_count_map = WeakKeyDictionary()
        self._dialog_map = WeakKeyDictionary()
        self._screen_window_map = WeakKeyDictionary()

    def create_window(self, frame = "world", position = None, rotation = None, startup = None, physical_scale = None, lock_world = False):
        number = self.counter + 1
        window_instance = None

        try:
            window_instance = translator_window("translator")

            if isinstance(frame, reference_object):
                frame_type = frame.type
            elif isinstance(frame, str):
                frame_type = parse_reference_object_type(frame)
            else:
                frame_type = frame

            frame = reference_object(frame_type)
            window_instance.title = "Translator %02d" % number
            window_instance.get_control_list()["combobox_frame"].selected_index = [reference_object_type.world, reference_object_type.left, reference_object_type.right, reference_object_type.head, reference_object_type.body,].index(frame_type)
            window_instance.reference_object = frame

            if startup is not None:
                window_instance.startup_position = startup
            elif (position is not None) and (frame_type in (reference_object_type.left, reference_object_type.right)):
                window_instance.startup_position = startup_position.none

            window_instance.position = (position if (position is not None) else vec3((-0.45) + ((number % 3) * 0.35), 0.05, -0.15))
            window_instance.rotation = (rotation if (rotation is not None) else (self.RIGHT_ROTATION if (frame_type == reference_object_type.right) else vec3()))

            if physical_scale is not None:
                window_instance.physical_scale = physical_scale
            elif frame_type == reference_object_type.right:
                window_instance.physical_scale = self.RIGHT_PHYSICAL_SCALE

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

            window_instance.get_control_list()["button_dialog"].on_click += button_dialog_click
            window_instance.get_control_list()["button_duplicate"].on_click += button_duplicate_click
            window_instance.get_screen_viewer_button().on_click += button_screen_viewer_click
            file = window_instance.menu.get_control_list()["menuitem_file"].get_control_list()
            file["menuitem_new"].on_click += button_duplicate_click
            file["menuitem_settings"].on_click += button_dialog_click
            file["menuitem_screen"].on_click += button_screen_viewer_click
            window_instance.on_closed += window_instance_closed

            if lock_world:
                window_instance.reparent("world", keep_world = True)
                window_instance.get_control_list()["combobox_frame"].selected_index = 0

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
            gap = source.physical_width + self.DUPLICATE_GAP
            source_pose = pose(source.position, quat.create_from_euler(source.rotation))
            initial_pose = source_pose * pose(vec3(gap * count, 0.0, self.DUPLICATE_DEPTH), quat())
            window_instance = self.create_window(source.reference_object, initial_pose.position, initial_pose.rotation.get_euler_angle_vector(), startup = startup_position.none, physical_scale = source.physical_scale, lock_world = True,)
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
        owner_pose = pose(owner.position, quat.create_from_euler(owner.rotation))
        initial_pose = owner_pose * pose(self.DIALOG_POSITION, quat())
        window_dialog.startup_position = startup_position.none
        window_dialog.reference_object = owner.reference_object
        window_dialog.position = initial_pose.position
        window_dialog.rotation = initial_pose.rotation.get_euler_angle_vector()
        window_dialog.physical_scale = owner.physical_scale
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
            viewer.title = "Screen viewer " + number
            owner_pose = owner.get_world_transform()
            viewer.physical_scale = owner.physical_scale
            viewer.reference_object = "world"

            if owner_pose is not None:
                source_pose = pose(owner.position, quat.create_from_euler(owner.rotation))
                initial_pose = source_pose * pose(self.SCREEN_WINDOW_POSITION, quat())
                viewer.startup_position = startup_position.none
                viewer.reference_object = owner.reference_object
                viewer.position = initial_pose.position
                viewer.rotation = initial_pose.rotation.get_euler_angle_vector()
                viewer.reparent("world", keep_world = True)
            else:
                viewer.startup_position = startup_position.center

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