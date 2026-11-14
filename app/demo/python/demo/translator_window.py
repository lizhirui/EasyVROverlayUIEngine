from weakref import ref
from easyvr.common.font import font
from easyvr.dialog.font_dialog import font_dialog
from demo.toolbar_demo_page import toolbar_demo_page
from easyvr.common.error import get_localized_error
from easyvr.control.grid import grid, grid_column, grid_selection_mode
from easyvr.control.menubar import menubar
from easyvr.control.menuitem import menuitem
from easyvr.control.label import label
from easyvr.control.textbox import textbox
from easyvr.control.combobox import combobox
from easyvr.control.listbox import listbox
from easyvr.control.listview import listview, listview_column, listview_row
from easyvr.control.button import button
from easyvr.control.checkbox import checkbox
from easyvr.control.radiobutton import radiobutton
from easyvr.control.numericupdown import numericupdown
from easyvr.control.slider import slider
from easyvr.control.progressbar import progressbar
from easyvr.control.image import image
from easyvr.control.panel import panel
from easyvr.control.scrollpanel import scrollpanel
from easyvr.control.splitter import splitter
from easyvr.control.treeview import treeview, tree_node
from easyvr.render.drawing_image import drawing_image
from easyvr.control.window import window
from easyvr.control.tabcontrol import tabcontrol
from easyvr.control.tabpage import tabpage
from demo.drawing_control import drawing_control
from demo.meter_control import meter_control

class translator_window(window):
    def __init__(self, name):
        super().__init__(name)
        self._dialog_font = None
        self._listview_sort_column = -1
        self._listview_sort_ascending = True
        self._listview_updating = False
        self._listview_data = []
        self._listview_data.append((1, "Engine", "Core", "Ready"))
        self._listview_data.append((2, "SDK", "Library", "Ready"))
        self._listview_data.append((3, "Desktop", "App", "Running"))
        self._listview_data.append((4, "Task Manager", "App", "Ready"))
        self._listview_data.append((5, "File Manager", "App", "Ready"))
        self._listview_data.append((6, "Pinyin IME", "IME", "Ready"))
        self._listview_data.append((7, "English IME", "IME", "Ready"))
        self._listview_data.append((8, "Japanese IME", "IME", "Ready"))
        self._listview_data.append((9, "US Keyboard", "Layout", "Ready"))
        self._listview_data.append((10, "SteamVR", "Driver", "Active"))
        self._listview_data.append((11, "Screen Capture", "Driver", "Active"))
        self._listview_data.append((12, "UI Designer", "Tool", "Planned"))
        self.title = "Translator / independent instance"
        self.rect.width = 640
        self.rect.height = 692
        label_caption = label("label_caption")
        label_caption.rect.left = 22
        label_caption.rect.top = 104
        label_caption.rect.width = 590
        label_caption.rect.height = 28
        label_caption.text = "Live tools / multi-window experiment"
        self.control_list.add(label_caption)
        textbox_text = textbox("textbox_text")
        textbox_text.rect.left = 22
        textbox_text.rect.top = 140
        textbox_text.rect.width = 596
        textbox_text.rect.height = 42
        textbox_text.text = "Hello VR"
        self.control_list.add(textbox_text)
        label_frame = label("label_frame")
        label_frame.rect.left = 22
        label_frame.rect.top = 198
        label_frame.rect.width = 150
        label_frame.rect.height = 25
        label_frame.text = "Reference frame"
        self.control_list.add(label_frame)
        combobox_frame = combobox("combobox_frame")
        combobox_frame.rect.left = 200
        combobox_frame.rect.top = 192
        combobox_frame.rect.width = 418
        combobox_frame.rect.height = 40
        combobox_frame.item_list = ["World", "Left controller", "Right controller", "Head", "Body"]
        self.control_list.add(combobox_frame)
        listbox_entry = listbox("listbox_entry")
        listbox_entry.rect.left = 22
        listbox_entry.rect.top = 252
        listbox_entry.rect.width = 282
        listbox_entry.rect.height = 120
        listbox_entry.item_list = ["Original text", "Translation", "Diagnostics", "History", "Session overview", "Controller tracking", "Window position", "Window rotation", "Reference object", "Body calibration", "Input routing", "Keyboard layout", "Input method", "Font preview", "Color preview", "Drawing command", "Frame timing", "Connection state", "Resource usage", "Scroll boundary",]
        self.control_list.add(listbox_entry)
        button_dialog = button("button_dialog")
        button_dialog.rect.left = 328
        button_dialog.rect.top = 252
        button_dialog.rect.width = 290
        button_dialog.rect.height = 42
        button_dialog.text = "Open modal settings"
        self.control_list.add(button_dialog)
        button_duplicate = button("button_duplicate")
        button_duplicate.rect.left = 328
        button_duplicate.rect.top = 308
        button_duplicate.rect.width = 290
        button_duplicate.rect.height = 42
        button_duplicate.text = "New instance"
        self.control_list.add(button_duplicate)
        label_error = label("label_error")
        label_error.rect.left = 22
        label_error.rect.top = 397
        label_error.rect.width = 590
        label_error.rect.height = 28
        label_error.visible = False
        self.control_list.add(label_error)
        tab_local = tabcontrol("tab_local")
        tab_local.rect.left = 22
        tab_local.rect.top = 444
        tab_local.rect.width = 596
        tab_local.rect.height = 220
        page_text = tabpage("page_text")
        tab_local.tabpage_list.add(page_text, "Text")
        textbox_unicode = textbox("textbox_unicode")
        textbox_unicode.rect.left = 12
        textbox_unicode.rect.top = 12
        textbox_unicode.rect.width = 560
        textbox_unicode.rect.height = 40
        textbox_unicode.text = "Graphemes: e\u0301 / \U0001f469\u200d\U0001f4bb"
        textbox_unicode.max_length = 64
        page_text.control_list.add(textbox_unicode)
        combobox_editable = combobox("combobox_editable")
        combobox_editable.rect.left = 12
        combobox_editable.rect.top = 70
        combobox_editable.rect.width = 560
        combobox_editable.rect.height = 40
        combobox_editable.editable = True
        combobox_editable.item_list = ["English", "\u4e2d\u6587", "\u65e5\u672c\u8a9e"]
        combobox_editable.text = "Type a native value"
        page_text.control_list.add(combobox_editable)
        page_custom = tabpage("page_custom")
        tab_local.tabpage_list.add(page_custom, "Drawing")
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
        tab_local.tabpage_list.add(page_scrolling, "Multiline")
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
        page_input = tabpage("page_input")
        tab_local.tabpage_list.add(page_input, "Inputs")
        check_option = checkbox("check_option")
        check_option.rect.left = 12
        check_option.rect.top = 12
        check_option.rect.width = 180
        check_option.rect.height = 36
        check_option.text = "Enable option"
        page_input.control_list.add(check_option)
        radio_first = radiobutton("radio_first")
        radio_first.rect.left = 205
        radio_first.rect.top = 12
        radio_first.rect.width = 160
        radio_first.rect.height = 36
        radio_first.text = "First choice"
        radio_first.checked = True
        page_input.control_list.add(radio_first)
        radio_second = radiobutton("radio_second")
        radio_second.rect.left = 375
        radio_second.rect.top = 12
        radio_second.rect.width = 180
        radio_second.rect.height = 36
        radio_second.text = "Second choice"
        page_input.control_list.add(radio_second)
        numeric_value = numericupdown("numeric_value")
        numeric_value.rect.left = 12
        numeric_value.rect.top = 65
        numeric_value.rect.width = 180
        numeric_value.rect.height = 42
        numeric_value.value = 42.0
        page_input.control_list.add(numeric_value)
        slider_value = slider("slider_value")
        slider_value.rect.left = 205
        slider_value.rect.top = 65
        slider_value.rect.width = 350
        slider_value.rect.height = 42
        slider_value.value = 65
        page_input.control_list.add(slider_value)
        progress_value = progressbar("progress_value")
        progress_value.rect.left = 12
        progress_value.rect.top = 130
        progress_value.rect.width = 543
        progress_value.rect.height = 30
        progress_value.value = 65
        page_input.control_list.add(progress_value)
        slider_source = ref(slider_value)
        owner = ref(self)

        def slider_value_changed(event):
            source = slider_source()

            if source is not None:
                progress_value.value = source.value

        slider_value.on_value_changed += slider_value_changed
        page_listview = tabpage("page_listview")
        listview_sample = listview("listview_sample")
        listview_sample.rect.left = 12
        listview_sample.rect.top = 40
        listview_sample.rect.width = 560
        listview_sample.rect.height = 142
        column_name = listview_column()
        column_name.text = "Name"
        column_name.width = 210
        column_type = listview_column()
        column_type.text = "Type"
        column_type.width = 150
        column_state = listview_column()
        column_state.text = "Status"
        column_state.width = 180
        listview_sample.column_list = [column_name, column_type, column_state]
        self._listview = listview_sample
        self.update_listview_row_list()
        page_listview.control_list.add(listview_sample)

        def listview_sample_column_click(event):
            target = owner()

            if target is not None:
                target.listview_sample_column_click(event)

        listview_sample.on_column_click += listview_sample_column_click
        page_gallery = tabpage("page_gallery")
        tab_local.tabpage_list.add(page_gallery, "Containers")
        split_view = splitter("split_view")
        split_view.rect.left = 12
        split_view.rect.top = 8
        split_view.rect.width = 560
        split_view.rect.height = 105
        tree_view = treeview("tree_view")
        tree_view.rect.width = 276
        tree_view.rect.height = 105
        tree_root = tree_node()
        tree_root.name = "project"
        tree_root.text = "Project"
        tree_engine = tree_node()
        tree_engine.name = "engine"
        tree_engine.text = "Engine"
        tree_sdk = tree_node()
        tree_sdk.name = "sdk"
        tree_sdk.text = "SDK"
        tree_root.child_list = [tree_engine, tree_sdk]
        tree_app = tree_node()
        tree_app.name = "app"
        tree_app.text = "Applications"
        tree_view.node_list = [tree_root, tree_app]
        tree_view.set_node_expanded("project", True)
        split_view.control_list.add(tree_view)
        image_view = image("image_view")
        image_view.rect.width = 276
        image_view.rect.height = 105
        image_view.source = drawing_image(2, 2, bytes([255, 102, 102, 255, 102, 255, 102, 255, 102, 102, 255, 255, 255, 255, 102, 255]))
        split_view.control_list.add(image_view)
        page_gallery.control_list.add(split_view)
        gallery_panel = panel("gallery_panel")
        gallery_panel.rect.left = 12
        gallery_panel.rect.top = 124
        gallery_panel.rect.width = 560
        gallery_panel.rect.height = 65
        gallery_panel.background_color = 0x274462FF
        scrolling_panel = scrollpanel("scrolling_panel")
        scrolling_panel.rect.left = 4
        scrolling_panel.rect.top = 4
        scrolling_panel.rect.width = 552
        scrolling_panel.rect.height = 57
        scroll_first = label("scroll_first")
        scroll_first.rect.width = 900
        scroll_first.rect.height = 35
        scroll_first.text = "Scroll this panel horizontally and vertically to inspect its clipped children."
        scrolling_panel.control_list.add(scroll_first)
        scroll_second = label("scroll_second")
        scroll_second.rect.top = 100
        scroll_second.rect.width = 900
        scroll_second.rect.height = 35
        scroll_second.text = "Second row reached by vertical scrolling."
        scrolling_panel.control_list.add(scroll_second)
        gallery_panel.control_list.add(scrolling_panel)
        page_gallery.control_list.add(gallery_panel)
        tab_local.tabpage_list.add(page_listview, "ListView")
        page_screen = tabpage("page_screen")
        tab_local.tabpage_list.add(page_screen, "Screen")
        label_screen = label("label_screen")
        label_screen.rect.left = 12
        label_screen.rect.top = 12
        label_screen.rect.width = 560
        label_screen.rect.height = 28
        label_screen.text = "View an available display in a separate window."
        page_screen.control_list.add(label_screen)
        button_screen_viewer = button("button_screen_viewer")
        button_screen_viewer.rect.left = 12
        button_screen_viewer.rect.top = 52
        button_screen_viewer.rect.width = 260
        button_screen_viewer.rect.height = 46
        button_screen_viewer.text = "Open screen viewer"
        page_screen.control_list.add(button_screen_viewer)
        tab_local.tabpage_list.add(self.create_grid_page(), "Grid")
        tab_local.tabpage_list.add(toolbar_demo_page("page_toolbar"), "Tools")
        self.control_list.add(tab_local)
        self.menu = self.create_menu()

        def combobox_frame_selection_changed(event):
            target = owner()

            if target is not None:
                target.combobox_frame_selection_changed(event)

        self.control_list["combobox_frame"].on_selection_changed += combobox_frame_selection_changed

    def populate_grid_sample(self):
        column_list = []

        for text, width, editable in [("Text", 160, True), ("Integer", 100, True), ("Float", 100, True), ("Bool", 90, True), ("ID (read only)", 150, False),]:
            column = grid_column()
            column.text = text
            column.width = width
            column.editable = editable
            column_list.append(column)

        self._grid_sample.column_list = column_list
        row_list = [("Locked name", 42, 1.5, True, "row-01"), ("SDK", -8, 2.75, False, "row-02"), ("Desktop", 0, 0.0, True, "row-03"), ("Task Manager", 128, 0.25, False, "row-04"), ("File Manager", 256, 0.5, True, "row-05"), ("Pinyin IME", 512, 1.0, False, "row-06"), ("English IME", 1024, 4.0, True, "row-07"), ("Japanese IME", 2048, 8.0, False, "row-08"),]
        self._grid_sample.row_count = len(row_list)

        for row, cell_list in enumerate(row_list):
            for column, value in enumerate(cell_list):
                self._grid_sample.set_cell_value(row, column, value)

    def create_grid_page(self):
        page_grid = tabpage("page_grid")
        grid_status = label("grid_status")
        grid_status.rect.left = 12
        grid_status.rect.top = 8
        grid_status.rect.width = 560
        grid_status.rect.height = 24
        grid_status.visible = False
        page_grid.control_list.add(grid_status)
        grid_sample = grid("grid_sample")
        grid_sample.rect.left = 12
        grid_sample.rect.top = 40
        grid_sample.rect.width = 560
        grid_sample.rect.height = 142
        grid_sample.multi_select = True
        self._grid_sample = grid_sample
        self._grid_status = grid_status
        self.populate_grid_sample()

        def validate_grid_cell(cell, value):
            if (cell.row == 0) and (cell.column == 0):
                return (False, get_localized_error("grid_cell_read_only"))

            return True

        grid_sample.set_edit_validator(validate_grid_cell)
        page_grid.control_list.add(grid_sample)
        owner = ref(self)

        def grid_edit_changed(event):
            target = owner()

            if target is not None:
                target.grid_edit_changed(event)

        grid_sample.on_edit_started += grid_edit_changed
        grid_sample.on_edit_committed += grid_edit_changed
        grid_sample.on_edit_cancelled += grid_edit_changed
        grid_sample.on_edit_failed += grid_edit_changed
        return page_grid

    def grid_edit_changed(self, event):
        failed = event.name == "edit_failed"
        self._grid_status.text = self._grid_sample.edit_error if failed else ""
        self._grid_status.visible = failed

    def open_font_dialog(self):
        if (self._dialog_font is not None) and (not self._dialog_font.closed):
            self._dialog_font.activate()
            return

        caption = self.control_list["label_caption"]
        dialog = font_dialog("demo_font")
        dialog.font = caption.font
        dialog.default_font = font()
        dialog_reference = ref(dialog)
        owner_reference = ref(self)

        def dialog_closed(event):
            selected = dialog_reference()
            owner = owner_reference()

            if ((selected is not None) and (owner is not None)) and (selected.accepted and (not owner.closed)):
                owner.control_list["label_caption"].font = selected.font

        dialog.on_closed += dialog_closed
        self._dialog_font = dialog
        dialog.show_dialog(self)

    def menu_item_click(self, event):
        name = event.source.name

        if name == "menu_close":
            self.close()
            return

        if name == "menu_font":
            self.open_font_dialog()
        elif name == "menu_grid":
            tab = self.control_list["tab_local"]
            tab.selected_index = tab.tabpage_list.get_index(tab.tabpage_list["page_grid"])
        elif name == "menu_multi":
            checked = event.source.checked
            self._grid_sample.multi_select = checked
        elif name == "menu_row":
            checked = event.source.checked
            self._grid_sample.selection_mode = (grid_selection_mode.row if checked else grid_selection_mode.cell)

    def create_menu(self):
        bar = menubar("menu_main")
        file = menuitem("menu_file")
        file.text = "&File"
        bar.item_list.add(file)
        create = menuitem("menu_new")
        create.text = "&New instance"
        create.shortcut = "Ctrl+N"
        file.submenu.add(create)
        settings = menuitem("menu_settings")
        settings.text = "&Open settings..."
        settings.shortcut = "Ctrl+O"
        file.submenu.add(settings)
        screen_viewer = menuitem("menu_screen")
        screen_viewer.text = "Open &screen viewer"
        screen_viewer.shortcut = "Ctrl+Shift+S"
        file.submenu.add(screen_viewer)
        separator = menuitem("menu_file_separator")
        separator.separator = True
        file.submenu.add(separator)
        close_item = menuitem("menu_close")
        close_item.text = "&Close"
        close_item.shortcut = "Ctrl+W"
        file.submenu.add(close_item)
        view = menuitem("menu_view")
        view.text = "&View"
        bar.item_list.add(view)
        show_grid = menuitem("menu_grid")
        show_grid.text = "&Grid"
        show_grid.shortcut = "Ctrl+G"
        view.submenu.add(show_grid)
        selection = menuitem("menu_selection")
        selection.text = "&Selection"
        view.submenu.add(selection)
        multi = menuitem("menu_multi")
        multi.text = "&Multiple cells"
        multi.checkable = True
        multi.checked = True
        selection.submenu.add(multi)
        row = menuitem("menu_row")
        row.text = "&Whole rows"
        row.checkable = True
        selection.submenu.add(row)
        tools = menuitem("menu_tools")
        tools.text = "&Tools"
        bar.item_list.add(tools)
        choose_font = menuitem("menu_font")
        choose_font.text = "&Font..."
        tools.submenu.add(choose_font)
        owner = ref(self)

        def menu_item_click(event):
            target = owner()

            if target is not None:
                target.menu_item_click(event)

        close_item.on_click += menu_item_click
        show_grid.on_click += menu_item_click
        multi.on_click += menu_item_click
        row.on_click += menu_item_click
        choose_font.on_click += menu_item_click
        return bar

    def get_screen_viewer_button(self):
        return self.control_list["tab_local"].tabpage_list["page_screen"].control_list["button_screen_viewer"]

    def update_listview_row_list(self):
        current_row_list = self._listview.row_list
        selected_index = self._listview.selected_index
        selected_id = (current_row_list[selected_index].id if (0 <= selected_index < len(current_row_list)) else None)

        if self._listview_sort_column < 0:
            row_list = []

            for row_id, name, item_type, state in self._listview_data:
                item = listview_row()
                item.id = row_id
                item.cell_list = [name, item_type, state]
                row_list.append(item)
        else:
            sort_key = lambda item: item.cell_list[self._listview_sort_column]
            sort_descending = not self._listview_sort_ascending
            row_list = sorted(current_row_list, key = sort_key, reverse = sort_descending)

        self._listview_updating = True

        try:
            self._listview.row_list = row_list
            self._listview.selected_index = next((index for index, item in enumerate(row_list) if item.id == selected_id), -1)
        finally:
            self._listview_updating = False

    def listview_sample_column_click(self, event):
        column_index = event.data.get_property("column_index", -1)

        if (column_index < 0) or (column_index > 2):
            return

        if column_index == self._listview_sort_column:
            self._listview_sort_ascending = not self._listview_sort_ascending
        else:
            self._listview_sort_column = column_index
            self._listview_sort_ascending = True

        self.update_listview_row_list()

    def combobox_frame_selection_changed(self, event):
        if not self.loaded:
            return

        frame_list = ("world", "left", "right", "head", "body")
        selected_index = self.control_list["combobox_frame"].selected_index

        if (selected_index < 0) or (selected_index >= len(frame_list)):
            return

        frame = frame_list[selected_index]

        try:
            self.reparent(frame, keep_world = True)
            self.control_list["label_error"].visible = False
        except (ValueError, RuntimeError) as exc:
            self.control_list["label_error"].text = str(exc)
            self.control_list["label_error"].visible = True
            previous_frame = self.reference_object
            self.control_list["combobox_frame"].selected_index = (frame_list.index(previous_frame) if (previous_frame in frame_list) else (-1))