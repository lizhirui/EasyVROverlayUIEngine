from easyvrui import reference_object
from easyvrui.geometry.vec3 import vec3

def set_up_scene(demo):
    demo.create_window(reference_object.world, vec3())
    window_right = demo.create_window(reference_object.right, vec3(0, 0.06, 0.2))
    window_right.rotation = vec3(-60, -90, 10)
    window_right.physical_scale = 0.28