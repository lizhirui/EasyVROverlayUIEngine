from easyvrui import get_user_error_message, reference_object
from weakref import ref
from easyvrui.common.font import font
from easyvrui.dialog.font_dialog import font_dialog
from easyvrui.common.error import get_localized_error
from easyvrui.control.grid import grid_selection_mode
from demo.translator_window_ui import translator_window_ui
from demo.toolbar_demo_page import toolbar_demo_page
from demo.drawing_control import drawing_control
from demo.meter_control import meter_control
from demo.window_layout import bind_window_layout

class translator_window(translator_window_ui):
    FRAME_ORDER = (reference_object.world, reference_object.left, reference_object.right, reference_object.head, reference_object.body,)

    def __init__(self, name):
        super().__init__(name)
        self._listview_sort_column = -1
        self._listview_sort_ascending = True
        self._replace_blank_control("blank_meter_local", meter_control("meter_local"))
        self._replace_blank_control("blank_drawing_local", drawing_control("drawing_local"))
        slider_value = self.slider_value
        progress_value = self.progressbar_value
        slider_source = ref(slider_value)
        owner = ref(self)

        def slider_value_changed(source, event):
            source = slider_source()

            if (source is not None) and (not source.disposed):
                progress_value.value = source.value

        slider_value.on_value_changed += slider_value_changed
        tree_view = self.treeview_view
        tree_view.node_list[0].expand()
        self._toolbar_behavior = toolbar_demo_page(self.tabpage_toolbar)
        self._toolbar_behavior.set_dialog_owner(self)
        bind_window_layout(self)

        def listview_sample_column_click(source, event):
            target = owner()

            if target is not None:
                target.listview_sample_column_click(event)

        self.listview_sample.on_column_click += listview_sample_column_click

        def validate_grid_cell(cell, value):
            if (cell.row == 0) and (cell.column == 0):
                return (False, get_localized_error("grid_cell_read_only"))

            return True

        self.grid_sample.set_edit_validator(validate_grid_cell)

        def grid_edit_changed(source, event):
            target = owner()

            if target is not None:
                target.grid_edit_changed(event)

        self.grid_sample.on_edit_started += grid_edit_changed
        self.grid_sample.on_edit_committed += grid_edit_changed
        self.grid_sample.on_edit_cancelled += grid_edit_changed
        self.grid_sample.on_edit_failed += grid_edit_changed

        def menu_item_click(source, event):
            target = owner()

            if target is not None:
                target.menu_item_click(source)

        file = self.menu.control_list["menuitem_file"]
        view = self.menu.control_list["menuitem_view"]
        selection = view.control_list["menuitem_selection"]
        tools = self.menu.control_list["menuitem_tools"]

        for item in [file.control_list["menuitem_close"], view.control_list["menuitem_grid"], selection.control_list["menuitem_multi"], selection.control_list["menuitem_row"], tools.control_list["menuitem_font"],]:
            item.on_click += menu_item_click

        def combobox_frame_selection_changed(source, event):
            target = owner()

            if target is not None:
                target.combobox_frame_selection_changed(event)

        self.control_list["combobox_frame"].on_selection_changed += combobox_frame_selection_changed

    def _replace_blank_control(self, name, item):
        page = self.control_list["tabcontrol_local"].page_list["tabpage_custom"]
        collection = page.control_list
        placeholder = collection[name]
        index = collection.index_of(placeholder)
        item.rect = placeholder.rect
        collection.insert(index, item)
        removed = collection.remove(placeholder)
        removed.dispose()

    def grid_edit_changed(self, event):
        failed = bool(event.error)
        self.label_grid_status.text = event.error
        self.label_grid_status.visible = failed

    def open_font_dialog(self):
        caption = self.label_caption
        selected = font_dialog(caption.font, owner = self, default_font = font())

        if ((selected is not None) and (not self.closed)) and (not caption.disposed):
            caption.font = selected

    def menu_item_click(self, source):
        name = source.name

        if name == "menuitem_close":
            self.close()
            return

        if name == "menuitem_font":
            self.open_font_dialog()
        elif name == "menuitem_grid":
            tab = self.control_list["tabcontrol_local"]
            tab.selected_index = tab.page_list.index_of(tab.page_list["tabpage_grid"])
        elif name == "menuitem_multi":
            checked = source.checked
            self.grid_sample.multi_select = checked
        elif name == "menuitem_row":
            checked = source.checked
            self.grid_sample.selection_mode = grid_selection_mode.row if checked else grid_selection_mode.cell

    def get_screen_viewer_button(self):
        return (self.control_list["tabcontrol_local"].page_list["tabpage_screen"].control_list["button_screen_viewer"])

    def sort_listview_item_list(self):
        column = self._listview_sort_column
        self.listview_sample.item_list = sorted(self.listview_sample.item_list, key = lambda item: item.cell_list[column], reverse = not self._listview_sort_ascending,)

    def listview_sample_column_click(self, event):
        column_index = event.index

        if (column_index < 0) or (column_index >= len(self.listview_sample.column_list)):
            return

        if column_index == self._listview_sort_column:
            self._listview_sort_ascending = not self._listview_sort_ascending
        else:
            self._listview_sort_column = column_index
            self._listview_sort_ascending = True

        self.sort_listview_item_list()

    def combobox_frame_selection_changed(self, event):
        if not self.loaded:
            return

        frame_list = self.FRAME_ORDER
        selected_index = self.control_list["combobox_frame"].selected_index

        if (selected_index < 0) or (selected_index >= len(frame_list)):
            return

        frame = frame_list[selected_index]

        try:
            self.reparent(frame, keep_world = True)
            self.control_list["label_error"].visible = False
        except (ValueError, RuntimeError) as exc:
            self.control_list["label_error"].text = get_user_error_message(exc)
            self.control_list["label_error"].visible = True
            previous_frame = self.reference_object
            self.control_list["combobox_frame"].selected_index = (frame_list.index(previous_frame) if (previous_frame in frame_list) else (-1))