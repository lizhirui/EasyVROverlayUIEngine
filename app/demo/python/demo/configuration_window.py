from weakref import ref
from demo.configuration_window_ui import configuration_window_ui

class configuration_window(configuration_window_ui):
    def __init__(self, name):
        super().__init__(name)
        owner = ref(self)

        def button_ok_click(event):
            target = owner()

            if target is not None:
                target.close(result = "ok")

        def button_cancel_click(event):
            target = owner()

            if target is not None:
                target.close()

        self.get_control_list()["button_ok"].on_click += button_ok_click
        self.get_control_list()["button_cancel"].on_click += button_cancel_click