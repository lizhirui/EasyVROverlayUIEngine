from weakref import ref
from easyvrui import menubar, rect

def copy_geometry(item):
    bounds = item.rect
    return (bounds.left, bounds.top, bounds.width, bounds.height)

def bind_window_layout(window):
    _, _, initial_width, initial_height = copy_geometry(window)
    item_list = tuple((ref(item), copy_geometry(item)) for item in window.control_list if not isinstance(item, menubar))
    owner = ref(window)

    def window_size_changed(source, event):
        target = owner()

        if target is None:
            return

        current = target.rect
        horizontal_scale = current.width / initial_width
        vertical_scale = current.height / initial_height

        for item_ref, original in item_list:
            item = item_ref()

            if item is not None:
                original_left, original_top, original_width, original_height = original
                left = round(original_left * horizontal_scale)
                right = round((original_left + original_width) * horizontal_scale)
                item_top = round(original_top * vertical_scale)
                bottom = round((original_top + original_height) * vertical_scale)
                item.rect = rect(left, item_top, right - left, bottom - item_top)

    window.on_size_changed += window_size_changed