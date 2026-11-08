from easyvr.control.label import label
from easyvr.control.textbox import textbox
from easyvr.control.combobox import combobox
from easyvr.control.listbox import listbox
from easyvr.control.button import button
from easyvr.control.window import window
from easyvr.control.tabcontrol import tabcontrol
from easyvr.control.tabpage import tabpage
from demo.drawing_control import drawing_control
from demo.meter_control import meter_control

class translator_window(window):
    def __init__(self, name):
        super().__init__(name)
        self.title = "Translator / independent instance"
        self.rect.width = 640
        self.rect.height = 660
        label_caption = label("label_caption")
        label_caption.rect.left = 22
        label_caption.rect.top = 72
        label_caption.rect.width = 590
        label_caption.rect.height = 28
        label_caption.text = "Live tools / multi-window experiment"
        self.control_list.add(label_caption)
        textbox_text = textbox("textbox_text")
        textbox_text.rect.left = 22
        textbox_text.rect.top = 108
        textbox_text.rect.width = 596
        textbox_text.rect.height = 42
        textbox_text.text = "Hello VR"
        self.control_list.add(textbox_text)
        label_frame = label("label_frame")
        label_frame.rect.left = 22
        label_frame.rect.top = 166
        label_frame.rect.width = 150
        label_frame.rect.height = 25
        label_frame.text = "Reference frame"
        self.control_list.add(label_frame)
        combobox_frame = combobox("combobox_frame")
        combobox_frame.rect.left = 200
        combobox_frame.rect.top = 160
        combobox_frame.rect.width = 418
        combobox_frame.rect.height = 40
        combobox_frame.item_list = ["World", "Left controller", "Right controller", "Head", "Body"]
        self.control_list.add(combobox_frame)
        listbox_entry = listbox("listbox_entry")
        listbox_entry.rect.left = 22
        listbox_entry.rect.top = 220
        listbox_entry.rect.width = 282
        listbox_entry.rect.height = 120
        listbox_entry.item_list = ["Original text", "Translation", "Diagnostics", "History", "Session overview", "Controller tracking", "Window position", "Window rotation", "Reference object", "Body calibration", "Input routing", "Keyboard layout", "Input method", "Font preview", "Color preview", "Drawing command", "Frame timing", "Connection state", "Resource usage", "Scroll boundary",]
        self.control_list.add(listbox_entry)
        button_dialog = button("button_dialog")
        button_dialog.rect.left = 328
        button_dialog.rect.top = 220
        button_dialog.rect.width = 290
        button_dialog.rect.height = 42
        button_dialog.text = "Open modal settings"
        self.control_list.add(button_dialog)
        button_duplicate = button("button_duplicate")
        button_duplicate.rect.left = 328
        button_duplicate.rect.top = 276
        button_duplicate.rect.width = 290
        button_duplicate.rect.height = 42
        button_duplicate.text = "New instance"
        self.control_list.add(button_duplicate)
        label_status = label("label_status")
        label_status.rect.left = 22
        label_status.rect.top = 365
        label_status.rect.width = 590
        label_status.rect.height = 28
        label_status.text = "Ready | both pointers have independent state"
        self.control_list.add(label_status)
        tab_local = tabcontrol("tab_local")
        tab_local.rect.left = 22
        tab_local.rect.top = 412
        tab_local.rect.width = 596
        tab_local.rect.height = 220
        page_text = tabpage("page_text")
        tab_local.tabpage_list.add(page_text, "Native text editing")
        textbox_unicode = textbox("textbox_unicode")
        textbox_unicode.rect.left = 12
        textbox_unicode.rect.top = 12
        textbox_unicode.rect.width = 560
        textbox_unicode.text = "Graphemes: e\u0301 / \U0001f469\u200d\U0001f4bb"
        textbox_unicode.max_length = 64
        page_text.control_list.add(textbox_unicode)
        combobox_editable = combobox("combobox_editable")
        combobox_editable.rect.left = 12
        combobox_editable.rect.top = 70
        combobox_editable.rect.width = 560
        combobox_editable.editable = True
        combobox_editable.item_list = ["English", "\u4e2d\u6587", "\u65e5\u672c\u8a9e"]
        combobox_editable.text = "Type a native value"
        page_text.control_list.add(combobox_editable)
        page_custom = tabpage("page_custom")
        tab_local.tabpage_list.add(page_custom, "Custom drawing / input")
        meter_local = meter_control("meter_local")
        meter_local.rect.left = 12
        meter_local.rect.top = 20
        meter_local.rect.width = 560
        meter_local.rect.height = 70
        page_custom.control_list.add(meter_local)
        drawing_local = drawing_control("drawing_local")
        drawing_local.rect.left = 12
        drawing_local.rect.top = 102
        drawing_local.rect.width = 560
        drawing_local.rect.height = 78
        page_custom.control_list.add(drawing_local)
        page_scrolling = tabpage("page_scrolling")
        tab_local.tabpage_list.add(page_scrolling, "Multiline / scrolling")
        label_scrolling = label("label_scrolling")
        label_scrolling.rect.left = 12
        label_scrolling.rect.top = 8
        label_scrolling.rect.width = 560
        label_scrolling.rect.height = 24
        label_scrolling.text = "Hover text or list, then move that hand's stick up / down."
        page_scrolling.control_list.add(label_scrolling)
        textbox_multiline = textbox("textbox_multiline")
        textbox_multiline.rect.left = 12
        textbox_multiline.rect.top = 40
        textbox_multiline.rect.width = 560
        textbox_multiline.rect.height = 140
        textbox_multiline.multiline = True
        textbox_multiline.horizontal_scrollbar_visible = True
        textbox_multiline.vertical_scrollbar_visible = True
        textbox_multiline.text = "\n".join("Line %02d | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling." % index for index in range(1, 41))
        page_scrolling.control_list.add(textbox_multiline)
        self.control_list.add(tab_local)
        self.control_list["combobox_frame"].on_selection_changed += self.combobox_frame_selection_changed
        self.control_list["listbox_entry"].on_selection_changed += self.listbox_entry_selection_changed

    def listbox_entry_selection_changed(self, event):
        self.control_list["label_status"].text = "Selected: " + (self.control_list["listbox_entry"].selected_item or "")

    def combobox_frame_selection_changed(self, event):
        if not self.loaded:
            return

        frame = ["world", "left", "right", "head", "body"][event.data["selected"]]

        try:
            self.reparent(frame, keep_world = True)
            self.control_list["label_status"].text = "Frame changed; world pose preserved"
        except ValueError as exc:
            self.control_list["label_status"].text = str(exc)
            self.control_list["combobox_frame"].selected_index = ["world", "left", "right", "head", "body",].index(self.reference_object)