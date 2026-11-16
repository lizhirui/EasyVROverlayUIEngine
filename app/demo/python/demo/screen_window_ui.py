from pathlib import Path
import easyvrui

class screen_window_ui(easyvrui.window):
    def __init__(self, name = "screen_window_ui"):
        super().__init__(name)
        self.label_display = easyvrui.label("label_display")
        self.combobox_display = easyvrui.combobox("combobox_display")
        self.label_screen_error = easyvrui.label("label_screen_error")
        self.screen_view = easyvrui.screen("screen_view")
        self.get_control_list().add(self.label_display)
        self.get_control_list().add(self.combobox_display)
        self.get_control_list().add(self.label_screen_error)
        self.get_control_list().add(self.screen_view)
        self.set_rect(easyvrui.rect(0, 0, 1024, 768))
        self.set_title("Screen viewer")
        self.set_title_font(easyvrui.font("Segoe UI", 20, False, False))
        self.label_display.set_font(easyvrui.font("Segoe UI", 20, False, False))
        self.label_display.set_rect(easyvrui.rect(24, 80, 120, 40))
        self.label_display.set_text("Display")
        self.combobox_display.set_font(easyvrui.font("Segoe UI", 20, False, False))
        self.combobox_display.set_rect(easyvrui.rect(156, 78, 844, 44))
        self.combobox_display.set_row_height(32)
        self.label_screen_error.set_font(easyvrui.font("Segoe UI", 18, False, False))
        self.label_screen_error.set_rect(easyvrui.rect(24, 138, 976, 28))
        self.label_screen_error.set_visible(False)
        self.screen_view.set_background_color(255)
        self.screen_view.set_rect(easyvrui.rect(24, 178, 976, 558))