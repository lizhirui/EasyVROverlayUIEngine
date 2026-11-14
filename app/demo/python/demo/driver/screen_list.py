from ctypes import (POINTER, WINFUNCTYPE, WinDLL, addressof, byref, c_int32, c_uint32, c_void_p, cast, create_string_buffer, wstring_at,)
from uuid import UUID
IID_DXGI_FACTORY1 = UUID("770aae78-f26f-4dba-a829-253c83d1b387").bytes_le
IID_DXGI_OUTPUT1 = UUID("00cddea8-939b-4b83-a340-a685226666cc").bytes_le
COM_QUERY_INTERFACE_INDEX = 0
COM_RELEASE_INDEX = 2
FACTORY_ENUM_ADAPTER_INDEX = 12
ADAPTER_ENUM_OUTPUT_INDEX = 7
ADAPTER_GET_DESCRIPTION_INDEX = 10
OUTPUT_GET_DESCRIPTION_INDEX = 7
DEVICE_NAME_LENGTH = 32
DESKTOP_RECTANGLE_OFFSET = 64
ATTACHED_TO_DESKTOP_OFFSET = 80
OUTPUT_DESCRIPTION_BYTE_COUNT = 96
ADAPTER_DESCRIPTION_BYTE_COUNT = 320
RECTANGLE_FIELD_BYTE_COUNT = 4

def get_com_method(object_pointer, index, result_type, *argument_type):
    address = cast(object_pointer, POINTER(POINTER(c_void_p)))[0][index]
    return WINFUNCTYPE(result_type, c_void_p, *argument_type)(address)

def release_com_object(object_pointer):
    if object_pointer.value:
        get_com_method(object_pointer, COM_RELEASE_INDEX, c_uint32)(object_pointer)

def get_available_screen_list():
    factory = c_void_p()
    identifier = create_string_buffer(IID_DXGI_FACTORY1)
    create_factory = WinDLL("dxgi.dll").CreateDXGIFactory1
    create_factory.argtypes = [c_void_p, POINTER(c_void_p)]
    create_factory.restype = c_int32

    if create_factory(byref(identifier), byref(factory)) < 0:
        return []

    result_list = []

    try:
        enumerate_adapter = get_com_method(factory, FACTORY_ENUM_ADAPTER_INDEX, c_int32, c_uint32, POINTER(c_void_p))
        adapter_index = 0

        while True:
            adapter = c_void_p()

            if enumerate_adapter(factory, adapter_index, byref(adapter)) < 0:
                break

            try:
                description = create_string_buffer(ADAPTER_DESCRIPTION_BYTE_COUNT)
                get_description = get_com_method(adapter, ADAPTER_GET_DESCRIPTION_INDEX, c_int32, c_void_p)

                if get_description(adapter, byref(description)) < 0:
                    continue

                enumerate_output = get_com_method(adapter, ADAPTER_ENUM_OUTPUT_INDEX, c_int32, c_uint32, POINTER(c_void_p))
                output_index = 0

                while True:
                    output = c_void_p()

                    if enumerate_output(adapter, output_index, byref(output)) < 0:
                        break

                    try:
                        description = create_string_buffer(OUTPUT_DESCRIPTION_BYTE_COUNT)
                        get_description = get_com_method(output, OUTPUT_GET_DESCRIPTION_INDEX, c_int32, c_void_p)

                        if get_description(output, byref(description)) < 0:
                            continue

                        name = wstring_at(addressof(description), DEVICE_NAME_LENGTH).split("\0", 1)[0]
                        left = c_int32.from_buffer_copy(description, DESKTOP_RECTANGLE_OFFSET).value
                        top = c_int32.from_buffer_copy(description, DESKTOP_RECTANGLE_OFFSET + RECTANGLE_FIELD_BYTE_COUNT).value
                        right = c_int32.from_buffer_copy(description, DESKTOP_RECTANGLE_OFFSET + (RECTANGLE_FIELD_BYTE_COUNT * 2)).value
                        bottom = c_int32.from_buffer_copy(description, DESKTOP_RECTANGLE_OFFSET + (RECTANGLE_FIELD_BYTE_COUNT * 3)).value
                        attached = c_int32.from_buffer_copy(description, ATTACHED_TO_DESKTOP_OFFSET).value
                        output1 = c_void_p()
                        output_identifier = create_string_buffer(IID_DXGI_OUTPUT1)
                        query_interface = get_com_method(output, COM_QUERY_INTERFACE_INDEX, c_int32, c_void_p, POINTER(c_void_p))

                        if ((not attached) or (right <= left) or (bottom <= top) or (query_interface(output, byref(output_identifier), byref(output1)) < 0)):
                            continue

                        release_com_object(output1)
                        result_list.append((len(result_list), name, right - left, bottom - top))
                    finally:
                        release_com_object(output)
                        output_index += 1
            finally:
                release_com_object(adapter)
                adapter_index += 1
    finally:
        release_com_object(factory)

    return result_list