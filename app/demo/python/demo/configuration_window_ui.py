from pathlib import Path
import easyvrui

class configuration_window_ui(easyvrui.window):
    def __init__(self, name = "configuration_window_ui"):
        super().__init__(name)
        self.label_info = easyvrui.label("label_info")
        self.textbox_value = easyvrui.textbox("textbox_value")
        self.button_ok = easyvrui.button("button_ok")
        self.button_cancel = easyvrui.button("button_cancel")
        self.control_list.add(self.label_info)
        self.control_list.add(self.textbox_value)
        self.control_list.add(self.button_ok)
        self.control_list.add(self.button_cancel)
        self.curvature_adjustable = True
        self.rect = easyvrui.rect(0, 0, 600, 242)
        self.resizable = True
        self.show_close_button = True
        self.title = "Modal settings"
        self.label_info.rect = easyvrui.rect(16, 20, 568, 30)
        self.label_info.text = "Only the owner branch is blocked."
        self.textbox_value.rect = easyvrui.rect(16, 62, 568, 42)
        self.textbox_value.text = "Dialog-local value"
        self.button_ok.rect = easyvrui.rect(60, 182, 232, 44)
        self.button_ok.text = "Apply"
        self.button_cancel.rect = easyvrui.rect(308, 182, 232, 44)
        self.button_cancel.text = "Cancel"