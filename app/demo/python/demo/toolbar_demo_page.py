from weakref import ref
from easyvr import (color_dialog, drawing_image, label, tabpage, toolbar, toolbar_button, tooltip, window,)

class toolbar_demo_page(tabpage):
    def __init__(self, name):
        super().__init__(name)
        self._count = 0
        self._dialog_color = None
        bar = toolbar("toolbar_sample")
        bar.rect.left = 12
        bar.rect.top = 12
        bar.rect.width = 560
        bar.rect.height = 40
        add = toolbar_button("tool_add")
        add.icon = self.create_icon("add")
        add.tooltip_text = "Add an item. The entire icon button responds to clicks or Enter."
        bar.button_list.add(add)
        reset = toolbar_button("tool_reset")
        reset.icon = self.create_icon("reset")
        reset.tooltip_text = "Reset the item count to zero."
        bar.button_list.add(reset)
        unavailable = toolbar_button("tool_unavailable")
        unavailable.icon = self.create_icon("remove")
        unavailable.tooltip_text = "This action is unavailable."
        unavailable.enabled = False
        bar.button_list.add(unavailable)
        separator = toolbar_button("separator_line")
        separator.separator = True
        bar.button_list.add(separator)
        color = toolbar_button("tool_color")
        color.icon = self.create_icon("color")
        color.tooltip_text = "Choose an RGBA color with the standard color dialog."
        bar.button_list.add(color)
        self.control_list.add(bar)
        status = label("toolbar_status")
        status.rect.left = 12
        status.rect.top = 70
        status.rect.width = 540
        status.rect.height = 30
        status.text = "Hover an icon for help; use Tab and Enter."
        self.control_list.add(status)
        help = tooltip("tooltip_status")
        help.target = status
        help.text = "This ordinary label uses the standalone tooltip component. Tooltips wrap at the window edge without reducing the font size."
        self.control_list.add(help)
        instruction = label("toolbar_instruction")
        instruction.rect.left = 12
        instruction.rect.top = 118
        instruction.rect.width = 540
        instruction.rect.height = 30
        instruction.text = "Hover the status label for a standalone tooltip."
        self.control_list.add(instruction)
        owner = ref(self)

        def add_click(event):
            target = owner()

            if target is not None:
                target._count += 1
                target.control_list["toolbar_status"].text = "Item count: " + str(target._count)

        def reset_click(event):
            target = owner()

            if target is not None:
                target._count = 0
                target.control_list["toolbar_status"].text = "Item count: 0"

        def color_click(event):
            target = owner()

            if target is not None:
                target.open_color_dialog()

        color.on_click += color_click
        add.on_click += add_click
        reset.on_click += reset_click

    def open_color_dialog(self):
        owner = self.parent

        while (owner is not None) and (not isinstance(owner, window)):
            owner = owner.parent

        if owner is None:
            return

        if (self._dialog_color is not None) and (not self._dialog_color.closed):
            self._dialog_color.activate()
            return

        dialog = color_dialog("demo_color")
        dialog.color = 0x4CB8FFFF
        dialog_reference = ref(dialog)
        status_reference = ref(self.control_list["toolbar_status"])

        def dialog_closed(event):
            selected = dialog_reference()
            status = status_reference()

            if (selected is not None) and (status is not None) and selected.accepted:
                status.text = f"Color: 0x{selected.color:08X}"
                status.background_color = selected.color

        dialog.on_closed += dialog_closed
        self._dialog_color = dialog
        dialog.show_dialog(owner)

    @staticmethod
    def create_icon(name):
        extent = 24
        pixel_data = bytearray((extent * extent) * 4)

        for y in range(extent):
            for x in range(extent):
                dx = x - 12
                dy = y - 12
                radius = (dx * dx) + (dy * dy)
                inside = (3 <= x <= 21) and (3 <= y <= 21)

                if name == "add":
                    painted = inside and (((-2) <= dx <= 2) or ((-2) <= dy <= 2))
                elif name == "reset":
                    painted = ((49 <= radius <= 100) and (not ((dx < 0) and (dy < 0)))) or ((2 <= x <= 9) and (3 <= y <= x))
                elif name == "color":
                    painted = radius <= 100
                else:
                    painted = inside and (((-2) <= (dx - dy) <= 2) or ((-2) <= (dx + dy) <= 2))

                if painted:
                    offset = ((y * extent) + x) * 4
                    red = ((x * 255) // (extent - 1)) if (name == "color") else 120
                    green = ((y * 255) // (extent - 1)) if (name == "color") else 210
                    blue = 128 if (name == "color") else 255
                    pixel_data[offset: offset + 4] = bytes([red, green, blue, 255])

        return drawing_image(extent, extent, pixel_data)