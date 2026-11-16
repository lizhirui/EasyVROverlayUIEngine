cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(engine_interface LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
include(GNUInstallDirs)
set(ENGINE_INTERFACE_HEADER_LIST
    drawing_image.h
    drawing_path.h
    easyvrui.h
    easyvrui/application.h
    easyvrui/application_catalog.h
    easyvrui/client/dialog_future.h
    easyvrui/common/color.h
    easyvrui/common/error.h
    easyvrui/common/error_diagnostic.h
    easyvrui/common/keyboard_key.h
    easyvrui/common/text_encoding.h
    easyvrui/common/u32string_hash.h
    easyvrui/common/value.h
    easyvrui/control/blank.h
    easyvrui/control/button.h
    easyvrui/control/checkbox.h
    easyvrui/control/combobox.h
    easyvrui/control/container_control.h
    easyvrui/control/control.h
    easyvrui/control/control_base.h
    easyvrui/control/control_collection.h
    easyvrui/control/grid.h
    easyvrui/control/image.h
    easyvrui/control/item_collection.h
    easyvrui/control/item_control.h
    easyvrui/control/label.h
    easyvrui/control/listbox.h
    easyvrui/control/listview.h
    easyvrui/control/menu_container.h
    easyvrui/control/menubar.h
    easyvrui/control/menuitem.h
    easyvrui/control/numericupdown.h
    easyvrui/control/panel.h
    easyvrui/control/progressbar.h
    easyvrui/control/property.h
    easyvrui/control/radiobutton.h
    easyvrui/control/reference_object.h
    easyvrui/control/screen.h
    easyvrui/control/scrollpanel.h
    easyvrui/control/selection_control.h
    easyvrui/control/slider.h
    easyvrui/control/splitter.h
    easyvrui/control/tabcontrol.h
    easyvrui/control/tabpage.h
    easyvrui/control/tabpage_collection.h
    easyvrui/control/text_control.h
    easyvrui/control/textbox.h
    easyvrui/control/toolbar.h
    easyvrui/control/toolbar_button.h
    easyvrui/control/toolbar_button_collection.h
    easyvrui/control/tooltip.h
    easyvrui/control/treeview.h
    easyvrui/control/view_state.h
    easyvrui/control/window.h
    easyvrui/dialog/color_dialog.h
    easyvrui/dialog/file_open_dialog.h
    easyvrui/dialog/file_save_dialog.h
    easyvrui/dialog/font_dialog.h
    easyvrui/dialog/inputbox.h
    easyvrui/dialog/messagebox.h
    easyvrui/event/event_container.h
    easyvrui/event/event_signal.h
    easyvrui/geometry/pose.h
    easyvrui/geometry/quat.h
    easyvrui/geometry/vec3.h
    easyvrui/input/input_provider.h
    easyvrui/localization/error.h
    easyvrui/localization/language_pack.h
    easyvrui/localization/request_error.h
    easyvrui/render/render_context.h
    easyvrui/render/render_style.h
    engine_interface_api.h
)
set(ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/public_include")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfaceHeaderPackage.cmake")
engine_interface_prune_managed_header("${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}" "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/..")
foreach(relative IN LISTS ENGINE_INTERFACE_HEADER_LIST)
    get_filename_component(directory "${relative}" DIRECTORY)
    file(MAKE_DIRECTORY "${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}/${directory}")
    configure_file("src/${relative}" "${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}/${relative}" COPYONLY)
endforeach()
configure_file("third_party/json/json.hpp" "${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}/json.hpp" COPYONLY)
include("${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfaceRuntime.cmake")
set(ENGINE_INTERFACE_UNICODE_DEFINITION_LIST UNI_ALGO_DISABLE_CASE UNI_ALGO_DISABLE_NORM UNI_ALGO_DISABLE_PROP UNI_ALGO_DISABLE_SCRIPT UNI_ALGO_DISABLE_SEGMENT_WORD)
foreach(type static shared)
    add_library(engine_interface_unicode_${type} OBJECT third_party/uni_algo/src/data.cpp)
    target_compile_features(engine_interface_unicode_${type} PRIVATE cxx_std_20)
    target_include_directories(engine_interface_unicode_${type} SYSTEM PRIVATE third_party/uni_algo/include)
    target_compile_definitions(engine_interface_unicode_${type} PRIVATE ${ENGINE_INTERFACE_UNICODE_DEFINITION_LIST})
    target_compile_options(engine_interface_unicode_${type} PRIVATE /W3 /utf-8 /EHsc)
    engine_interface_configure_runtime(engine_interface_unicode_${type} "${type}")
endforeach()
file(GLOB_RECURSE ENGINE_INTERFACE_SOURCE_LIST CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
add_library(engine_interface_static STATIC ${ENGINE_INTERFACE_SOURCE_LIST})
add_library(engine_interface SHARED ${ENGINE_INTERFACE_SOURCE_LIST})
foreach(target engine_interface_static engine_interface)
    if(target STREQUAL "engine_interface_static")
        set(type static)
    else()
        set(type shared)
    endif()
    engine_interface_configure_runtime(${target} "${type}")
    set_property(TARGET ${target} PROPERTY INTERFACE_EASYVRUI_LINK_TYPE "${type}")
    set_property(TARGET ${target} APPEND PROPERTY COMPATIBLE_INTERFACE_STRING EASYVRUI_LINK_TYPE)
    target_sources(${target} PRIVATE $<TARGET_OBJECTS:engine_interface_unicode_${type}>)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/src/easyvrui" "${CMAKE_CURRENT_SOURCE_DIR}/src/driver/text" "${CMAKE_CURRENT_SOURCE_DIR}/src/driver/process" "${CMAKE_CURRENT_SOURCE_DIR}/third_party/json" PUBLIC $<BUILD_INTERFACE:${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}> $<BUILD_INTERFACE:${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}/easyvrui> $<BUILD_INTERFACE:${ENGINE_INTERFACE_PUBLIC_INCLUDE_DIRECTORY}> $<INSTALL_INTERFACE:include> $<INSTALL_INTERFACE:include/easyvrui>)

    if(EASYVRUI_BUILD_TESTS OR ENGINE_INTERFACE_ENABLE_PRIVATE_TEST_INTERFACE)
        target_include_directories(${target} INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src> $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/easyvrui> $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/driver/text> $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/driver/process>)
    endif()
    target_include_directories(${target} SYSTEM PRIVATE third_party/magic_enum/include third_party/uni_algo/include)
    target_compile_features(${target} PUBLIC cxx_std_20)
    target_compile_definitions(${target} PUBLIC UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX SCHANNEL_USE_BLACKLISTS SECURITY_WIN32 _WIN32_WINNT=0x0A00 WINVER=0x0A00 PRIVATE ${ENGINE_INTERFACE_UNICODE_DEFINITION_LIST} ENGINE_INTERFACE_RESOURCE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/languages")
    target_link_libraries(${target} PUBLIC ws2_32 bcrypt crypt32 secur32 dwrite shell32 ole32 windowscodecs mpr)
    target_compile_options(${target} PUBLIC /Zc:preprocessor PRIVATE /W4 /permissive- /utf-8 /EHsc /bigobj)
endforeach()
target_compile_definitions(engine_interface_static PUBLIC ENGINE_INTERFACE_STATIC)
target_compile_definitions(engine_interface PRIVATE ENGINE_INTERFACE_BUILD)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_custom_target(engine_interface_language_resource ALL COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/languages" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/languages" VERBATIM)
else()
    add_custom_target(engine_interface_language_resource ALL)
endif()
add_dependencies(engine_interface_static engine_interface_language_resource)
add_dependencies(engine_interface engine_interface_language_resource)
list(SORT ENGINE_INTERFACE_HEADER_LIST)
set(ENGINE_INTERFACE_INSTALL_HEADER_CODE [=[
include("@CMAKE_CURRENT_LIST_DIR@/cmake/EngineInterfaceHeaderPackage.cmake")
set(ENGINE_INTERFACE_HEADER_LIST "@ENGINE_INTERFACE_HEADER_LIST@")
engine_interface_prune_managed_header("$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/@CMAKE_INSTALL_INCLUDEDIR@" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}" "@CMAKE_CURRENT_SOURCE_DIR@/..")
]=])
string(CONFIGURE "${ENGINE_INTERFACE_INSTALL_HEADER_CODE}" ENGINE_INTERFACE_INSTALL_HEADER_CODE @ONLY)
install(CODE "${ENGINE_INTERFACE_INSTALL_HEADER_CODE}")

foreach(relative IN LISTS ENGINE_INTERFACE_HEADER_LIST)
    get_filename_component(directory "${relative}" DIRECTORY)
    install(FILES "src/${relative}" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/${directory}")
endforeach()
install(TARGETS engine_interface engine_interface_static EXPORT EngineInterfaceTargets RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(EXPORT EngineInterfaceTargets NAMESPACE engine_interface:: DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/EngineInterface")
install(FILES third_party/json/json.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY languages/ DESTINATION "${CMAKE_INSTALL_BINDIR}/languages")
install(FILES "${CMAKE_CURRENT_LIST_DIR}/cmake/synchronize_sdk_tree.py" "${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfaceHeaderPackage.cmake" "${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfaceConfig.cmake" "${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfaceApplication.cmake" "${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfacePythonBinding.cmake" "${CMAKE_CURRENT_LIST_DIR}/cmake/EngineInterfaceRuntime.cmake" "${CMAKE_CURRENT_LIST_DIR}/cmake/application.manifest" DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/EngineInterface")