from easyvrui._driver.ipc.native_module import engine_interface_native as _native
application_category = _native.application_category
application_runtime = _native.application_runtime
application_entry = _native.application_entry
application_window = _native.application_window
application_snapshot = _native.application_snapshot
read_application_entry = _native.read_application_entry
launch_application = _native.launch_application
get_application_snapshot_list = _native.get_application_snapshot_list
terminate_application = _native.terminate_application
close_application_window = _native.close_application_window
request_application_snapshot_list = _native.request_application_snapshot_list
request_terminate_application = _native.request_terminate_application
request_close_application_window = _native.request_close_application_window