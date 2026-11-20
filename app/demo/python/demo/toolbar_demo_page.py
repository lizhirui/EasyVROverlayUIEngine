from weakref import ref
from easyvrui import color_dialog

class toolbar_demo_page:
    def __init__(self, page):
        self._page_reference = ref(page)
        self._count = 0
        self._dialog_owner = None
        bar = page.control_list["toolbar_sample"]
        add = bar.button_list["toolbar_button_add"]
        reset = bar.button_list["toolbar_button_reset"]
        color = bar.button_list["toolbar_button_color"]
        status = page.control_list["label_toolbar_status"]
        owner = ref(self)
        status_reference = ref(status)

        def add_click(source, event):
            target = owner()
            status = status_reference()

            if ((target is not None) and (status is not None)) and (not status.disposed):
                target._count += 1
                status.text = "Item count: " + str(target._count)

        def reset_click(source, event):
            target = owner()
            status = status_reference()

            if ((target is not None) and (status is not None)) and (not status.disposed):
                target._count = 0
                status.text = "Item count: 0"

        def color_click(source, event):
            target = owner()

            if target is not None:
                target.open_color_dialog()

        color.on_click += color_click
        add.on_click += add_click
        reset.on_click += reset_click

    def set_dialog_owner(self, owner):
        self._dialog_owner = None if (owner is None) else ref(owner)

    def open_color_dialog(self):
        page = self._page_reference()

        if (page is None) or page.disposed:
            return

        owner = None if (self._dialog_owner is None) else self._dialog_owner()

        if (owner is None) or owner.disposed or owner.closed:
            return

        status = page.control_list["label_toolbar_status"]
        selected = color_dialog(0x4CB8FFFF, owner = owner)

        if ((selected is not None) and (not owner.closed)) and (not status.disposed):
            status.text = f"Color: 0x{selected:08X}"
            status.background_color = selected