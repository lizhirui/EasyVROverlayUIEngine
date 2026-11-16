from easyvrui import get_reference_object_type_name
from weakref import ref
from easyvrui.common.font import font
from easyvrui.dialog.font_dialog import font_dialog
from easyvrui.common.error import get_localized_error
from easyvrui.control.grid import grid_selection_mode
from demo.translator_window_ui import translator_window_ui
from demo.toolbar_demo_page import toolbar_demo_page
from demo.drawing_control import drawing_control
from demo.meter_control import meter_control

class translator_window(translator_window_ui):
    def __init__(self, name):
        super().__init__(name)
        self._listview_sort_column = -1
        self._listview_sort_ascending = True
        self._listview_updating = False
        self._replace_blank_control("blank_meter_local", meter_control("meter_local"))
        self._replace_blank_control("blank_drawing_local", drawing_control("drawing_local"))
        slider_value = self.slider_value
        progress_value = self.progressbar_value
        slider_source = ref(slider_value)
        owner = ref(self)

        def slider_value_changed(event):
            source = slider_source()

            if (source is not None) and (not source.get_disposed()):
                progress_value.value = source.value

        slider_value.on_value_changed += slider_value_changed
        tree_view = self.treeview_view
        tree_view.set_node_expanded("project", True)
        self._toolbar_behavior = toolbar_demo_page(self.tabpage_toolbar)
        self._toolbar_behavior.set_dialog_owner(self)

        def listview_sample_column_click(event):
            target = owner()

            if target is not None:
                target.listview_sample_column_click(event)

        self.listview_sample.on_column_click += listview_sample_column_click

        def validate_grid_cell(cell, value):
            if (cell.row == 0) and (cell.column == 0):
                return (False, get_localized_error("grid_cell_read_only"))

            return True

        self.grid_sample.set_edit_validator(validate_grid_cell)

        def grid_edit_changed(event):
            target = owner()

            if target is not None:
                target.grid_edit_changed(event)

        self.grid_sample.on_edit_started += grid_edit_changed
        self.grid_sample.on_edit_committed += grid_edit_changed
        self.grid_sample.on_edit_cancelled += grid_edit_changed
        self.grid_sample.on_edit_failed += grid_edit_changed

        def menu_item_click(event):
            target = owner()

            if target is not None:
                target.menu_item_click(event)

        file = self.menu.get_control_list()["menuitem_file"]
        view = self.menu.get_control_list()["menuitem_view"]
        selection = view.get_control_list()["menuitem_selection"]
        tools = self.menu.get_control_list()["menuitem_tools"]

        for item in [file.get_control_list()["menuitem_close"], view.get_control_list()["menuitem_grid"], selection.get_control_list()["menuitem_multi"], selection.get_control_list()["menuitem_row"], tools.get_control_list()["menuitem_font"],]:
            item.on_click += menu_item_click

        def combobox_frame_selection_changed(event):
            target = owner()

            if target is not None:
                target.combobox_frame_selection_changed(event)

        self.get_control_list()["combobox_frame"].on_selection_changed += combobox_frame_selection_changed

    def _replace_blank_control(self, name, item):
        page = self.get_control_list()["tabcontrol_local"].page_list["tabpage_custom"]
        collection = page.get_control_list()
        placeholder = collection[name]
        index = collection.get_index(placeholder)
        item.rect = placeholder.rect
        collection.insert(index, item)
        removed = collection.remove(placeholder)
        removed.dispose()

    def grid_edit_changed(self, event):
        failed = event.name == "edit_failed"
        self.label_grid_status.text = self.grid_sample.edit_error if failed else ""
        self.label_grid_status.visible = failed

    def open_font_dialog(self):
        caption = self.label_caption
        selected = font_dialog(caption.font, owner = self, default_font = font())

        if ((selected is not None) and (not self.closed)) and (not caption.get_disposed()):
            caption.font = selected

    def menu_item_click(self, event):
        name = event.source.name

        if name == "menuitem_close":
            self.close()
            return

        if name == "menuitem_font":
            self.open_font_dialog()
        elif name == "menuitem_grid":
            tab = self.get_control_list()["tabcontrol_local"]
            tab.selected_index = tab.page_list.get_index(tab.page_list["tabpage_grid"])
        elif name == "menuitem_multi":
            checked = event.source.checked
            self.grid_sample.multi_select = checked
        elif name == "menuitem_row":
            checked = event.source.checked
            self.grid_sample.selection_mode = grid_selection_mode.row if checked else grid_selection_mode.cell

    def get_screen_viewer_button(self):
        return (self.get_control_list()["tabcontrol_local"].page_list["tabpage_screen"].get_control_list()["button_screen_viewer"])

    def update_listview_row_list(self):
        current_row_list = self.listview_sample.row_list
        selected_index = self.listview_sample.selected_index
        selected_id = (current_row_list[selected_index].id if (0 <= selected_index < len(current_row_list)) else None)

        if self._listview_sort_column < 0:
            row_list = list(current_row_list)
        else:
            sort_key = lambda item: item.cell_list[self._listview_sort_column]
            sort_descending = not self._listview_sort_ascending
            row_list = sorted(current_row_list, key = sort_key, reverse = sort_descending)

        self._listview_updating = True

        try:
            self.listview_sample.row_list = row_list
            self.listview_sample.selected_index = next((index for index, item in enumerate(row_list) if item.id == selected_id), -1)
        finally:
            self._listview_updating = False

    def listview_sample_column_click(self, event):
        column_index = event.data.get("column_index", -1)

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
        selected_index = self.get_control_list()["combobox_frame"].selected_index

        if (selected_index < 0) or (selected_index >= len(frame_list)):
            return

        frame = frame_list[selected_index]

        try:
            self.reparent(frame, keep_world = True)
            self.get_control_list()["label_error"].visible = False
        except (ValueError, RuntimeError) as exc:
            self.get_control_list()["label_error"].text = str(exc)
            self.get_control_list()["label_error"].visible = True
            previous_frame = get_reference_object_type_name(self.reference_object.type)
            self.get_control_list()["combobox_frame"].selected_index = (frame_list.index(previous_frame) if (previous_frame in frame_list) else (-1))