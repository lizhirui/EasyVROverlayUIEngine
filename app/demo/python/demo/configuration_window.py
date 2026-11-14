from weakref import ref
from easyvr.control.label import label
from easyvr.control.textbox import textbox
from easyvr.control.button import button
from easyvr.control.window import window

class configuration_window(window):
    def __init__(self, name):
        super().__init__(name)
        self.title = "Modal settings"
        self.rect.width = 640
        self.rect.height = 330
        label_info = label("label_info")
        label_info.rect.left = 24
        label_info.rect.top = 72
        label_info.rect.width = 590
        label_info.rect.height = 30
        label_info.text = "Only the owner branch is blocked."
        self.control_list.add(label_info)
        textbox_value = textbox("textbox_value")
        textbox_value.rect.left = 24
        textbox_value.rect.top = 124
        textbox_value.rect.width = 590
        textbox_value.rect.height = 42
        textbox_value.text = "Dialog-local value"
        self.control_list.add(textbox_value)
        button_ok = button("button_ok")
        button_ok.rect.left = 24
        button_ok.rect.top = 220
        button_ok.rect.width = 280
        button_ok.rect.height = 44
        button_ok.text = "Apply"
        self.control_list.add(button_ok)
        button_cancel = button("button_cancel")
        button_cancel.rect.left = 330
        button_cancel.rect.top = 220
        button_cancel.rect.width = 280
        button_cancel.rect.height = 44
        button_cancel.text = "Cancel"
        self.control_list.add(button_cancel)
        owner = ref(self)

        def button_ok_click(event):
            target = owner()

            if target is not None:
                target.close(result = "ok")

        def button_cancel_click(event):
            target = owner()

            if target is not None:
                target.close()

        self.control_list["button_ok"].on_click += button_ok_click
        self.control_list["button_cancel"].on_click += button_cancel_click