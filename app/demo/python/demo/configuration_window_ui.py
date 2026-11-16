from pathlib import Path
import easyvrui

class configuration_window_ui(easyvrui.window):
    def __init__(self, name = "configuration_window_ui"):
        super().__init__(name)
        self.label_info = easyvrui.label("label_info")
        self.textbox_value = easyvrui.textbox("textbox_value")
        self.button_ok = easyvrui.button("button_ok")
        self.button_cancel = easyvrui.button("button_cancel")
        self.get_control_list().add(self.label_info)
        self.get_control_list().add(self.textbox_value)
        self.get_control_list().add(self.button_ok)
        self.get_control_list().add(self.button_cancel)
        self.set_curvature_adjustable(True)
        self.set_rect(easyvrui.rect(0, 0, 640, 330))
        self.set_resizable(True)
        self.set_show_close_button(True)
        self.set_title("Modal settings")
        self.label_info.set_rect(easyvrui.rect(24, 72, 590, 30))
        self.label_info.set_text("Only the owner branch is blocked.")
        self.textbox_value.set_rect(easyvrui.rect(24, 124, 590, 42))
        self.textbox_value.set_text("Dialog-local value")
        self.button_ok.set_rect(easyvrui.rect(24, 220, 280, 44))
        self.button_ok.set_text("Apply")
        self.button_cancel.set_rect(easyvrui.rect(330, 220, 280, 44))
        self.button_cancel.set_text("Cancel")