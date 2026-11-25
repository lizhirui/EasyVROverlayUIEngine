from easyvrui._driver.ipc.native_module import engine_interface_native as _native
from easyvrui.event.event_container import event_container
event_args = _native.event_args
cancel_event_args = _native.cancel_event_args
key_event_args = _native.key_event_args
text_input_event_args = _native.text_input_event_args
pointer_event_args = _native.pointer_event_args
scroll_event_args = _native.scroll_event_args
interaction_end_event_args = _native.interaction_end_event_args
property_changed_event_args = _native.property_changed_event_args
control_collection_event_args = _native.control_collection_event_args
menu_item_event_args = _native.menu_item_event_args
tabpage_event_args = _native.tabpage_event_args
listview_column_event_args = _native.listview_column_event_args
listview_item_event_args = _native.listview_item_event_args
grid_column_event_args = _native.grid_column_event_args
grid_cell_event_args = _native.grid_cell_event_args
tree_node_event_args = _native.tree_node_event_args
render_error_event_args = _native.render_error_event_args
controller_event_args = _native.controller_event_args
global_pointer_event_args_t = _native.global_pointer_event_args_t
control_input_event_args = _native.control_input_event_args
control_input_type = _native.control_input_type
__all__ = ["event_args", "cancel_event_args", "key_event_args", "text_input_event_args", "pointer_event_args", "scroll_event_args", "interaction_end_event_args", "property_changed_event_args", "control_collection_event_args", "menu_item_event_args", "tabpage_event_args", "listview_column_event_args", "listview_item_event_args", "grid_column_event_args", "grid_cell_event_args", "tree_node_event_args", "render_error_event_args", "controller_event_args", "global_pointer_event_args_t", "control_input_event_args", "control_input_type", "event_container",]