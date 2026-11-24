from pathlib import Path
import easyvrui

class screen_window_ui(easyvrui.window):
    def __init__(self, name = "screen_window_ui"):
        super().__init__(name)
        self.label_display = easyvrui.label("label_display")
        self.combobox_display = easyvrui.combobox("combobox_display")
        self.label_screen_error = easyvrui.label("label_screen_error")
        self.label_frame_rate = easyvrui.label("label_frame_rate")
        self.screen_view = easyvrui.screen("screen_view")
        self.control_list.add(self.label_display)
        self.control_list.add(self.combobox_display)
        self.control_list.add(self.label_screen_error)
        self.control_list.add(self.label_frame_rate)
        self.control_list.add(self.screen_view)
        self.rect = easyvrui.rect(0, 0, 984, 680)
        self.title = "Screen viewer"
        self.title_font = easyvrui.font("Segoe UI", 20, False, False)
        self.label_display.font = easyvrui.font("Segoe UI", 20, False, False)
        self.label_display.rect = easyvrui.rect(4, 12, 120, 40)
        self.label_display.text = "Display"
        self.combobox_display.font = easyvrui.font("Segoe UI", 20, False, False)
        self.combobox_display.rect = easyvrui.rect(136, 10, 844, 44)
        self.combobox_display.row_height = 32
        self.label_screen_error.font = easyvrui.font("Segoe UI", 18, False, False)
        self.label_screen_error.rect = easyvrui.rect(4, 70, 644, 28)
        self.label_screen_error.visible = False
        self.label_frame_rate.font = easyvrui.font("Segoe UI", 18, False, False)
        self.label_frame_rate.horizontal_alignment = easyvrui.horizontal_alignment.right
        self.label_frame_rate.rect = easyvrui.rect(660, 70, 320, 28)
        self.label_frame_rate.text = "Capture 0.0 / Render 0.0 FPS"
        self.screen_view.accept_keyboard = True
        self.screen_view.accept_pointer = True
        self.screen_view.background_color = 255
        self.screen_view.rect = easyvrui.rect(4, 110, 976, 558)