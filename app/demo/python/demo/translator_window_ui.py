from pathlib import Path
import easyvrui

class translator_window_ui(easyvrui.window):
    def __init__(self, name = "translator_window_ui"):
        super().__init__(name)
        self.label_caption = easyvrui.label("label_caption")
        self.textbox_text = easyvrui.textbox("textbox_text")
        self.label_frame = easyvrui.label("label_frame")
        self.combobox_frame = easyvrui.combobox("combobox_frame")
        self.listbox_entry = easyvrui.listbox("listbox_entry")
        self.button_dialog = easyvrui.button("button_dialog")
        self.button_duplicate = easyvrui.button("button_duplicate")
        self.label_error = easyvrui.label("label_error")
        self.tabcontrol_local = easyvrui.tabcontrol("tabcontrol_local")
        self.tabpage_text = easyvrui.tabpage("tabpage_text")
        self.textbox_unicode = easyvrui.textbox("textbox_unicode")
        self.combobox_editable = easyvrui.combobox("combobox_editable")
        self.tabpage_custom = easyvrui.tabpage("tabpage_custom")
        self.blank_meter_local = easyvrui.blank("blank_meter_local")
        self.blank_drawing_local = easyvrui.blank("blank_drawing_local")
        self.tabpage_scrolling = easyvrui.tabpage("tabpage_scrolling")
        self.label_scrolling = easyvrui.label("label_scrolling")
        self.textbox_multiline = easyvrui.textbox("textbox_multiline")
        self.tabpage_input = easyvrui.tabpage("tabpage_input")
        self.checkbox_option = easyvrui.checkbox("checkbox_option")
        self.radiobutton_first = easyvrui.radiobutton("radiobutton_first")
        self.radiobutton_second = easyvrui.radiobutton("radiobutton_second")
        self.numericupdown_value = easyvrui.numericupdown("numericupdown_value")
        self.slider_value = easyvrui.slider("slider_value")
        self.progressbar_value = easyvrui.progressbar("progressbar_value")
        self.tabpage_gallery = easyvrui.tabpage("tabpage_gallery")
        self.splitter_view = easyvrui.splitter("splitter_view")
        self.treeview_view = easyvrui.treeview("treeview_view")
        self.image_view = easyvrui.image("image_view")
        self.panel_gallery = easyvrui.panel("panel_gallery")
        self.scrollpanel_scrolling = easyvrui.scrollpanel("scrollpanel_scrolling")
        self.label_scroll_first = easyvrui.label("label_scroll_first")
        self.label_scroll_second = easyvrui.label("label_scroll_second")
        self.tabpage_listview = easyvrui.tabpage("tabpage_listview")
        self.listview_sample = easyvrui.listview("listview_sample")
        self.tabpage_screen = easyvrui.tabpage("tabpage_screen")
        self.label_screen = easyvrui.label("label_screen")
        self.button_screen_viewer = easyvrui.button("button_screen_viewer")
        self.tabpage_grid = easyvrui.tabpage("tabpage_grid")
        self.label_grid_status = easyvrui.label("label_grid_status")
        self.grid_sample = easyvrui.grid("grid_sample")
        self.tabpage_toolbar = easyvrui.tabpage("tabpage_toolbar")
        self.toolbar_sample = easyvrui.toolbar("toolbar_sample")
        self.toolbar_button_add = easyvrui.toolbar_button("toolbar_button_add")
        self.toolbar_button_reset = easyvrui.toolbar_button("toolbar_button_reset")
        self.toolbar_button_unavailable = easyvrui.toolbar_button("toolbar_button_unavailable")
        self.toolbar_button_separator_line = easyvrui.toolbar_button("toolbar_button_separator_line")
        self.toolbar_button_color = easyvrui.toolbar_button("toolbar_button_color")
        self.label_toolbar_status = easyvrui.label("label_toolbar_status")
        self.label_toolbar_instruction = easyvrui.label("label_toolbar_instruction")
        self.menubar_main = easyvrui.menubar("menubar_main")
        self.menuitem_file = easyvrui.menuitem("menuitem_file")
        self.menuitem_new = easyvrui.menuitem("menuitem_new")
        self.menuitem_settings = easyvrui.menuitem("menuitem_settings")
        self.menuitem_screen = easyvrui.menuitem("menuitem_screen")
        self.menuitem_file_separator = easyvrui.menuitem("menuitem_file_separator")
        self.menuitem_close = easyvrui.menuitem("menuitem_close")
        self.menuitem_view = easyvrui.menuitem("menuitem_view")
        self.menuitem_grid = easyvrui.menuitem("menuitem_grid")
        self.menuitem_selection = easyvrui.menuitem("menuitem_selection")
        self.menuitem_multi = easyvrui.menuitem("menuitem_multi")
        self.menuitem_row = easyvrui.menuitem("menuitem_row")
        self.menuitem_tools = easyvrui.menuitem("menuitem_tools")
        self.menuitem_font = easyvrui.menuitem("menuitem_font")
        self.control_list.add(self.label_caption)
        self.control_list.add(self.textbox_text)
        self.control_list.add(self.label_frame)
        self.control_list.add(self.combobox_frame)
        self.control_list.add(self.listbox_entry)
        self.control_list.add(self.button_dialog)
        self.control_list.add(self.button_duplicate)
        self.control_list.add(self.label_error)
        self.control_list.add(self.tabcontrol_local)
        self.tabpage_text.text = "Text"
        self.tabcontrol_local.page_list.add(self.tabpage_text)
        self.tabpage_text.control_list.add(self.textbox_unicode)
        self.tabpage_text.control_list.add(self.combobox_editable)
        self.tabpage_custom.text = "Drawing"
        self.tabcontrol_local.page_list.add(self.tabpage_custom)
        self.tabpage_custom.control_list.add(self.blank_meter_local)
        self.tabpage_custom.control_list.add(self.blank_drawing_local)
        self.tabpage_scrolling.text = "Multiline"
        self.tabcontrol_local.page_list.add(self.tabpage_scrolling)
        self.tabpage_scrolling.control_list.add(self.label_scrolling)
        self.tabpage_scrolling.control_list.add(self.textbox_multiline)
        self.tabpage_input.text = "Inputs"
        self.tabcontrol_local.page_list.add(self.tabpage_input)
        self.tabpage_input.control_list.add(self.checkbox_option)
        self.tabpage_input.control_list.add(self.radiobutton_first)
        self.tabpage_input.control_list.add(self.radiobutton_second)
        self.tabpage_input.control_list.add(self.numericupdown_value)
        self.tabpage_input.control_list.add(self.slider_value)
        self.tabpage_input.control_list.add(self.progressbar_value)
        self.tabpage_gallery.text = "Containers"
        self.tabcontrol_local.page_list.add(self.tabpage_gallery)
        self.tabpage_gallery.control_list.add(self.splitter_view)
        self.splitter_view.control_list.add(self.treeview_view)
        self.splitter_view.control_list.add(self.image_view)
        self.tabpage_gallery.control_list.add(self.panel_gallery)
        self.panel_gallery.control_list.add(self.scrollpanel_scrolling)
        self.scrollpanel_scrolling.control_list.add(self.label_scroll_first)
        self.scrollpanel_scrolling.control_list.add(self.label_scroll_second)
        self.tabpage_listview.text = "ListView"
        self.tabcontrol_local.page_list.add(self.tabpage_listview)
        self.tabpage_listview.control_list.add(self.listview_sample)
        self.tabpage_screen.text = "Screen"
        self.tabcontrol_local.page_list.add(self.tabpage_screen)
        self.tabpage_screen.control_list.add(self.label_screen)
        self.tabpage_screen.control_list.add(self.button_screen_viewer)
        self.tabpage_grid.text = "Grid"
        self.tabcontrol_local.page_list.add(self.tabpage_grid)
        self.tabpage_grid.control_list.add(self.label_grid_status)
        self.tabpage_grid.control_list.add(self.grid_sample)
        self.tabpage_toolbar.text = "Tools"
        self.tabcontrol_local.page_list.add(self.tabpage_toolbar)
        self.tabpage_toolbar.control_list.add(self.toolbar_sample)
        self.tabpage_toolbar.control_list.add(self.label_toolbar_status)
        self.tabpage_toolbar.control_list.add(self.label_toolbar_instruction)
        self.control_list.add(self.menubar_main)
        self.menubar_main.control_list.add(self.menuitem_file)
        self.menuitem_file.control_list.add(self.menuitem_new)
        self.menuitem_file.control_list.add(self.menuitem_settings)
        self.menuitem_file.control_list.add(self.menuitem_screen)
        self.menuitem_file.control_list.add(self.menuitem_file_separator)
        self.menuitem_file.control_list.add(self.menuitem_close)
        self.menubar_main.control_list.add(self.menuitem_view)
        self.menuitem_view.control_list.add(self.menuitem_grid)
        self.menuitem_view.control_list.add(self.menuitem_selection)
        self.menuitem_selection.control_list.add(self.menuitem_multi)
        self.menuitem_selection.control_list.add(self.menuitem_row)
        self.menubar_main.control_list.add(self.menuitem_tools)
        self.menuitem_tools.control_list.add(self.menuitem_font)
        self.rect = easyvrui.rect(0, 0, 640, 692)
        self.title = "Translator / independent instance"
        self.label_caption.rect = easyvrui.rect(22, 104, 590, 28)
        self.label_caption.text = "Live tools / multi-window experiment"
        self.textbox_text.rect = easyvrui.rect(22, 140, 596, 42)
        self.textbox_text.text = "Hello VR"
        self.label_frame.rect = easyvrui.rect(22, 198, 150, 25)
        self.label_frame.text = "Reference frame"
        self.combobox_frame.item_list = ["World", "Left controller", "Right controller", "Head", "Body",]
        self.combobox_frame.rect = easyvrui.rect(200, 192, 418, 40)
        self.listbox_entry.item_list = ["Original text", "Translation", "Diagnostics", "History", "Session overview", "Controller tracking", "Window position", "Window rotation", "Reference object", "Body calibration", "Input routing", "Keyboard layout", "Input method", "Font preview", "Color preview", "Drawing command", "Frame timing", "Connection state", "Resource usage", "Scroll boundary",]
        self.listbox_entry.rect = easyvrui.rect(22, 252, 282, 120)
        self.button_dialog.rect = easyvrui.rect(328, 252, 290, 42)
        self.button_dialog.text = "Open modal settings"
        self.button_duplicate.rect = easyvrui.rect(328, 308, 290, 42)
        self.button_duplicate.text = "New instance"
        self.label_error.rect = easyvrui.rect(22, 397, 590, 28)
        self.label_error.visible = False
        self.tabcontrol_local.rect = easyvrui.rect(22, 444, 596, 220)
        self.textbox_unicode.max_length = 64
        self.textbox_unicode.rect = easyvrui.rect(12, 12, 560, 40)
        self.textbox_unicode.text = "Graphemes: e\U00000301 / \U0001f469\U0000200d\U0001f4bb"
        self.combobox_editable.dropdown_style = easyvrui.combobox_dropdown_style.dropdown
        self.combobox_editable.item_list = ["English", "\U00004e2d\U00006587", "\U000065e5\U0000672c\U00008a9e",]
        self.combobox_editable.rect = easyvrui.rect(12, 70, 560, 40)
        self.combobox_editable.text = "Type a native value"
        self.blank_meter_local.rect = easyvrui.rect(12, 20, 560, 70)
        self.blank_drawing_local.rect = easyvrui.rect(12, 102, 560, 78)
        self.label_scrolling.rect = easyvrui.rect(12, 8, 560, 24)
        self.label_scrolling.text = "Hover text or list, then move that hand's stick up / down."
        self.textbox_multiline.horizontal_scrollbar_visible = True
        self.textbox_multiline.multiline = True
        self.textbox_multiline.rect = easyvrui.rect(12, 40, 560, 140)
        self.textbox_multiline.text = "Line 01 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 02 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 03 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 04 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 05 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 06 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 07 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 08 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 09 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 10 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 11 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 12 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 13 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 14 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 15 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 16 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 17 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 18 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 19 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 20 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 21 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 22 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 23 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 24 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 25 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 26 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 27 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 28 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 29 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 30 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 31 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 32 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 33 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 34 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 35 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 36 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 37 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 38 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 39 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling.\x0aLine 40 | Edit this multiline sample, drag either scrollbar, or use the pointing hand's stick to scroll vertically. The end of this long line tests horizontal scrolling."
        self.textbox_multiline.vertical_scrollbar_visible = True
        self.checkbox_option.rect = easyvrui.rect(12, 12, 180, 36)
        self.checkbox_option.text = "Enable option"
        self.radiobutton_first.checked = True
        self.radiobutton_first.rect = easyvrui.rect(205, 12, 160, 36)
        self.radiobutton_first.text = "First choice"
        self.radiobutton_second.rect = easyvrui.rect(375, 12, 180, 36)
        self.radiobutton_second.text = "Second choice"
        self.numericupdown_value.rect = easyvrui.rect(12, 65, 180, 42)
        self.numericupdown_value.value = 42.0
        self.slider_value.rect = easyvrui.rect(205, 65, 350, 42)
        self.slider_value.value = 65
        self.progressbar_value.rect = easyvrui.rect(12, 130, 543, 30)
        self.progressbar_value.value = 65
        self.splitter_view.rect = easyvrui.rect(12, 8, 560, 105)
        project = easyvrui.tree_node("Project", tag = "project")
        project.node_list = [easyvrui.tree_node("Engine", tag = "engine"), easyvrui.tree_node("SDK", tag = "sdk")]
        self.treeview_view.node_list = [project, easyvrui.tree_node("Applications", tag = "app")]
        self.treeview_view.rect = easyvrui.rect(0, 60, 276, 105)
        self.image_view.source = easyvrui.drawing_image.load_file(str(Path(__file__).resolve().parent / "resources/translator_window_ui_30.image"))
        self.image_view.rect = easyvrui.rect(0, 60, 276, 105)
        self.panel_gallery.background_color = 658793215
        self.panel_gallery.rect = easyvrui.rect(12, 124, 560, 65)
        self.scrollpanel_scrolling.rect = easyvrui.rect(4, 4, 552, 57)
        self.label_scroll_first.rect = easyvrui.rect(0, 60, 900, 35)
        self.label_scroll_first.text = ("Scroll this panel horizontally and vertically to inspect its clipped children.")
        self.label_scroll_second.rect = easyvrui.rect(0, 100, 900, 35)
        self.label_scroll_second.text = "Second row reached by vertical scrolling."
        listview_sample_column_0 = easyvrui.listview_column()
        listview_sample_column_0.text = "Name"
        listview_sample_column_0.width = 210
        listview_sample_column_1 = easyvrui.listview_column()
        listview_sample_column_1.text = "Type"
        listview_sample_column_1.width = 150
        listview_sample_column_2 = easyvrui.listview_column()
        listview_sample_column_2.text = "Status"
        listview_sample_column_2.width = 180
        self.listview_sample.column_list = [listview_sample_column_0, listview_sample_column_1, listview_sample_column_2,]
        self.listview_sample.item_list = [easyvrui.listview_item(["Engine", "Core", "Ready"]), easyvrui.listview_item(["SDK", "Library", "Ready"]), easyvrui.listview_item(["Desktop", "App", "Running"]), easyvrui.listview_item(["Task Manager", "App", "Ready"]), easyvrui.listview_item(["File Manager", "App", "Ready"]), easyvrui.listview_item(["Pinyin IME", "IME", "Ready"]), easyvrui.listview_item(["English IME", "IME", "Ready"]), easyvrui.listview_item(["Japanese IME", "IME", "Ready"]), easyvrui.listview_item(["US Keyboard", "Layout", "Ready"]), easyvrui.listview_item(["SteamVR", "Driver", "Active"]), easyvrui.listview_item(["Screen Capture", "Driver", "Active"]), easyvrui.listview_item(["UI Designer", "Tool", "Planned"]),]
        self.listview_sample.rect = easyvrui.rect(12, 40, 560, 142)
        self.label_screen.rect = easyvrui.rect(12, 12, 560, 28)
        self.label_screen.text = "View an available display in a separate window."
        self.button_screen_viewer.rect = easyvrui.rect(12, 52, 260, 46)
        self.button_screen_viewer.text = "Open screen viewer"
        self.label_grid_status.rect = easyvrui.rect(12, 8, 560, 24)
        self.label_grid_status.visible = False
        grid_sample_column_0 = easyvrui.grid_column()
        grid_sample_column_0.text = "Text"
        grid_sample_column_0.width = 160
        grid_sample_column_0.editable = True
        grid_sample_column_1 = easyvrui.grid_column()
        grid_sample_column_1.text = "Integer"
        grid_sample_column_1.width = 100
        grid_sample_column_1.editable = True
        grid_sample_column_2 = easyvrui.grid_column()
        grid_sample_column_2.text = "Float"
        grid_sample_column_2.width = 100
        grid_sample_column_2.editable = True
        grid_sample_column_3 = easyvrui.grid_column()
        grid_sample_column_3.text = "Bool"
        grid_sample_column_3.width = 90
        grid_sample_column_3.editable = True
        grid_sample_column_4 = easyvrui.grid_column()
        grid_sample_column_4.text = "ID (read only)"
        grid_sample_column_4.width = 150
        grid_sample_column_4.editable = False
        self.grid_sample.column_list = [grid_sample_column_0, grid_sample_column_1, grid_sample_column_2, grid_sample_column_3, grid_sample_column_4,]
        self.grid_sample.row_count = 8
        self.grid_sample[0, 0] = "Locked name"
        self.grid_sample[0, 1] = 42
        self.grid_sample[0, 2] = 1.5
        self.grid_sample[0, 3] = True
        self.grid_sample[0, 4] = "row-01"
        self.grid_sample[1, 0] = "SDK"
        self.grid_sample[1, 1] = -8
        self.grid_sample[1, 2] = 2.75
        self.grid_sample[1, 3] = False
        self.grid_sample[1, 4] = "row-02"
        self.grid_sample[2, 0] = "Desktop"
        self.grid_sample[2, 1] = 0
        self.grid_sample[2, 2] = 0.0
        self.grid_sample[2, 3] = True
        self.grid_sample[2, 4] = "row-03"
        self.grid_sample[3, 0] = "Task Manager"
        self.grid_sample[3, 1] = 128
        self.grid_sample[3, 2] = 0.25
        self.grid_sample[3, 3] = False
        self.grid_sample[3, 4] = "row-04"
        self.grid_sample[4, 0] = "File Manager"
        self.grid_sample[4, 1] = 256
        self.grid_sample[4, 2] = 0.5
        self.grid_sample[4, 3] = True
        self.grid_sample[4, 4] = "row-05"
        self.grid_sample[5, 0] = "Pinyin IME"
        self.grid_sample[5, 1] = 512
        self.grid_sample[5, 2] = 1.0
        self.grid_sample[5, 3] = False
        self.grid_sample[5, 4] = "row-06"
        self.grid_sample[6, 0] = "English IME"
        self.grid_sample[6, 1] = 1024
        self.grid_sample[6, 2] = 4.0
        self.grid_sample[6, 3] = True
        self.grid_sample[6, 4] = "row-07"
        self.grid_sample[7, 0] = "Japanese IME"
        self.grid_sample[7, 1] = 2048
        self.grid_sample[7, 2] = 8.0
        self.grid_sample[7, 3] = False
        self.grid_sample[7, 4] = "row-08"
        self.grid_sample.multi_select = True
        self.grid_sample.rect = easyvrui.rect(12, 40, 560, 142)
        self.toolbar_button_add.separator = False
        self.toolbar_button_add.enabled = True
        self.toolbar_button_add.tooltip_text = ("Add an item. The entire icon button responds to clicks or Enter.")
        self.toolbar_button_add.icon = easyvrui.drawing_image.load_file(str(Path(__file__).resolve().parent / "resources/translator_window_ui_44_button_0.ico"))
        self.toolbar_sample.button_list.add(self.toolbar_button_add)
        self.toolbar_button_reset.separator = False
        self.toolbar_button_reset.enabled = True
        self.toolbar_button_reset.tooltip_text = "Reset the item count to zero."
        self.toolbar_button_reset.icon = easyvrui.drawing_image.load_file(str(Path(__file__).resolve().parent / "resources/translator_window_ui_44_button_1.ico"))
        self.toolbar_sample.button_list.add(self.toolbar_button_reset)
        self.toolbar_button_unavailable.separator = False
        self.toolbar_button_unavailable.enabled = False
        self.toolbar_button_unavailable.tooltip_text = "This action is unavailable."
        self.toolbar_button_unavailable.icon = easyvrui.drawing_image.load_file(str(Path(__file__).resolve().parent / "resources/translator_window_ui_44_button_2.ico"))
        self.toolbar_sample.button_list.add(self.toolbar_button_unavailable)
        self.toolbar_button_separator_line.separator = True
        self.toolbar_button_separator_line.enabled = True
        self.toolbar_button_separator_line.tooltip_text = ""
        self.toolbar_sample.button_list.add(self.toolbar_button_separator_line)
        self.toolbar_button_color.separator = False
        self.toolbar_button_color.enabled = True
        self.toolbar_button_color.tooltip_text = "Choose an RGBA color with the standard color dialog."
        self.toolbar_button_color.icon = easyvrui.drawing_image.load_file(str(Path(__file__).resolve().parent / "resources/translator_window_ui_44_button_4.ico"))
        self.toolbar_sample.button_list.add(self.toolbar_button_color)
        self.toolbar_sample.rect = easyvrui.rect(12, 12, 560, 40)
        self.label_toolbar_status.rect = easyvrui.rect(12, 70, 540, 30)
        self.label_toolbar_status.text = "Hover an icon for help; use Tab and Enter."
        self.label_toolbar_status.tooltip_text = ("This label has a hover tip. The tip wraps to fit the window.")
        self.label_toolbar_instruction.rect = easyvrui.rect(12, 118, 540, 30)
        self.label_toolbar_instruction.text = "Hover the status label for a tip."
        self.menuitem_file.text = "&File"
        self.menuitem_new.shortcut = "Ctrl+N"
        self.menuitem_new.text = "&New instance"
        self.menuitem_settings.shortcut = "Ctrl+O"
        self.menuitem_settings.text = "&Open settings..."
        self.menuitem_screen.shortcut = "Ctrl+Shift+S"
        self.menuitem_screen.text = "Open &screen viewer"
        self.menuitem_file_separator.separator = True
        self.menuitem_close.shortcut = "Ctrl+W"
        self.menuitem_close.text = "&Close"
        self.menuitem_view.text = "&View"
        self.menuitem_grid.shortcut = "Ctrl+G"
        self.menuitem_grid.text = "&Grid"
        self.menuitem_selection.text = "&Selection"
        self.menuitem_multi.checkable = True
        self.menuitem_multi.checked = True
        self.menuitem_multi.text = "&Multiple cells"
        self.menuitem_row.checkable = True
        self.menuitem_row.text = "&Whole rows"
        self.menuitem_tools.text = "&Tools"
        self.menuitem_font.text = "&Font..."