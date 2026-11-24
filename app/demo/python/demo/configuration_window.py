from easyvrui import dialog_result
from weakref import ref
from demo.configuration_window_ui import configuration_window_ui
from demo.window_layout import bind_window_layout

class configuration_window(configuration_window_ui):
    def __init__(self, name):
        super().__init__(name)
        owner = ref(self)

        def button_ok_click(source, event):
            target = owner()

            if target is not None:
                target.dialog_result = dialog_result.ok

        def button_cancel_click(source, event):
            target = owner()

            if target is not None:
                target.close()

        self.control_list["button_ok"].on_click += button_ok_click
        self.control_list["button_cancel"].on_click += button_cancel_click
        bind_window_layout(self)