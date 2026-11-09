cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_engine LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX SCHANNEL_USE_BLACKLISTS SECURITY_WIN32 _WIN32_WINNT=0x0A00 WINVER=0x0A00)
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(easyvr_asio INTERFACE)
target_include_directories(easyvr_asio SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio/include")
target_compile_definitions(easyvr_asio INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED)

add_library(easyvr_core STATIC src/common/error.cpp src/common/error_diagnostic.cpp src/common/value.cpp src/common/text_encoding.cpp src/localization/language_pack.cpp src/localization/error_language.cpp src/serialization/frame_encode.cpp src/serialization/json_encode.cpp src/serialization/error_encode.cpp src/serialization/geometry_encode.cpp src/core/service_runtime.cpp src/core/input_router.cpp src/geometry/vec3.cpp src/geometry/quat.cpp src/geometry/pose.cpp src/render/drawing_reader.cpp src/render/command/drawing_command.cpp src/render/command/fill_rectangle_command.cpp src/render/command/outline_rectangle_command.cpp src/render/command/draw_line_command.cpp src/render/command/draw_text_command.cpp src/render/command/push_clip_command.cpp src/render/command/pop_clip_command.cpp src/render/drawing_context.cpp src/render/command/fill_ellipse_command.cpp src/render/command/outline_ellipse_command.cpp src/render/command/fill_rounded_rectangle_command.cpp src/render/command/outline_rounded_rectangle_command.cpp src/render/command/draw_image_command.cpp src/render/command/fill_path_command.cpp src/render/command/outline_path_command.cpp)
target_include_directories(easyvr_core PUBLIC src third_party/json third_party/openvr)

target_sources(easyvr_core PRIVATE src/common/protocol_key.cpp src/common/keyboard_key.cpp src/core/input_provider_manager.cpp)
target_include_directories(easyvr_core SYSTEM PRIVATE third_party/magic_enum/include)
target_compile_options(easyvr_core PUBLIC /Zc:preprocessor PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_library(easyvr_process STATIC src/driver/process/process_watch.cpp src/driver/process/application_environment.cpp src/driver/process/stop_signal.cpp)
target_include_directories(easyvr_process PUBLIC src)
target_link_libraries(easyvr_process PUBLIC easyvr_core)
target_compile_options(easyvr_process PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_library(easyvr_ipc STATIC src/driver/ipc/ipc_connection.cpp src/driver/ipc/ipc_event_queue.cpp src/driver/ipc/ipc_server.cpp src/driver/ipc/bootstrap_server.cpp src/driver/ipc/bootstrap_connection.cpp src/driver/ipc/ipc_security.cpp src/driver/ipc/tls_server.cpp src/driver/ipc/tls_connection.cpp src/driver/ipc/tls_server_credential.cpp src/driver/ipc/ipc_transport.cpp)
target_include_directories(easyvr_ipc PUBLIC src)
target_link_libraries(easyvr_ipc PUBLIC easyvr_core easyvr_process easyvr_asio ws2_32 iphlpapi advapi32 bcrypt crypt32 ncrypt secur32)
target_compile_options(easyvr_ipc PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_library(easyvr_graphics STATIC src/driver/graphics/graphics_renderer.cpp src/driver/graphics/graphics_error.cpp)
target_link_libraries(easyvr_graphics PUBLIC easyvr_core d3d11 d2d1 dwrite dxgi)
target_compile_options(easyvr_graphics PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_library(easyvr_openvr STATIC third_party/openvr/src/openvr_api_public.cpp third_party/openvr/src/jsoncpp.cpp third_party/openvr/src/vrcore/dirtools_public.cpp third_party/openvr/src/vrcore/envvartools_public.cpp third_party/openvr/src/vrcore/pathtools_public.cpp third_party/openvr/src/vrcore/sharedlibtools_public.cpp third_party/openvr/src/vrcore/hmderrors_public.cpp third_party/openvr/src/vrcore/vrpathregistry_public.cpp third_party/openvr/src/vrcore/strtools_public.cpp)
target_include_directories(easyvr_openvr PUBLIC third_party/openvr PRIVATE third_party/openvr/src third_party/openvr/src/vrcore)
target_compile_definitions(easyvr_openvr PUBLIC OPENVR_BUILD_STATIC PRIVATE VR_API_PUBLIC VRCORE_NO_PLATFORM WIN64 _CRT_SECURE_NO_WARNINGS _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING _SILENCE_CXX20_CODECVT_FACETS_DEPRECATION_WARNING)
target_compile_options(easyvr_openvr PRIVATE /W3 /utf-8 /EHsc /UUNICODE /U_UNICODE)

add_library(easyvr_steamvr STATIC src/driver/steamvr/openvr_runtime.cpp src/driver/steamvr/steamvr_input.cpp src/driver/steamvr/overlay_manager.cpp src/driver/steamvr/check_vr.cpp)
target_link_libraries(easyvr_steamvr PUBLIC easyvr_graphics easyvr_process easyvr_openvr)
target_compile_options(easyvr_steamvr PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_custom_target(easyvr_language_resource ALL COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/languages" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/languages" VERBATIM)
add_custom_target(easyvr_action_resource ALL COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/actions" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/actions" VERBATIM)

add_library(easyvr_input STATIC src/driver/keyboard/keyboard_policy.cpp src/driver/keyboard/keyboard_broker.cpp src/driver/keyboard/keyboard_decoder.cpp)
target_link_libraries(easyvr_input PUBLIC easyvr_core user32 advapi32)
target_compile_options(easyvr_input PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_library(easyvr_clipboard STATIC src/driver/clipboard/clipboard.cpp)
target_include_directories(easyvr_clipboard PUBLIC src)
target_link_libraries(easyvr_clipboard PUBLIC easyvr_core user32)
target_compile_options(easyvr_clipboard PRIVATE /W4 /permissive- /utf-8 /EHsc)

add_executable(easyvr_engine src/main.cpp src/core/engine_configuration.cpp src/core/engine_host.cpp src/core/desktop_application.cpp)
add_dependencies(easyvr_engine easyvr_language_resource easyvr_action_resource)
target_link_libraries(easyvr_engine PRIVATE easyvr_ipc easyvr_steamvr easyvr_input easyvr_clipboard)
target_compile_options(easyvr_engine PRIVATE /W4 /permissive- /utf-8 /EHsc)
