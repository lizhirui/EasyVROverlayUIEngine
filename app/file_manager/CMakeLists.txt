cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_file_manager LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvrui_volume_query driver/volume_query_main.cpp driver/volume_query.cpp)
engine_interface_configure_process_manifest(easyvrui_volume_query)
target_compile_features(easyvrui_volume_query PRIVATE cxx_std_20)
target_compile_definitions(easyvrui_volume_query PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
set_target_properties(easyvrui_volume_query PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_executable(easyvrui_file_manager main.cpp file_manager_window.cpp file_manager_window_ui.cpp driver/drive_management.cpp driver/volume_query.cpp driver/shell_management.cpp driver/filesystem_watcher.cpp driver/file_manager_language.cpp icon_view.cpp)
easyvrui_embed_language(easyvrui_file_manager file_manager)
set_property(TARGET easyvrui_file_manager PROPERTY EASYVRUI_INSTALL_BUILD_RESOURCE_LIST "$<TARGET_FILE_NAME:easyvrui_volume_query>")
set_property(TARGET easyvrui_file_manager PROPERTY EASYVRUI_INSTALL_SOURCE_RESOURCE_LIST "file_manager.json")
target_sources(easyvrui_file_manager PRIVATE application_support.cpp driver/configuration_file.cpp)
add_dependencies(easyvrui_file_manager easyvrui_volume_query)
target_compile_features(easyvrui_file_manager PRIVATE cxx_std_20)
target_link_libraries(easyvrui_file_manager PRIVATE shell32 shlwapi user32 gdi32 ole32 uuid mpr)
easyvrui_link_selected_api(easyvrui_file_manager)
target_include_directories(easyvrui_file_manager PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
easyvrui_deploy_runtime(easyvrui_file_manager "${EASYVRUI_API_LINK_SHARED}")

if(MSVC)
    target_compile_options(easyvrui_volume_query PRIVATE /W4 /permissive- /utf-8 /EHsc)
    target_compile_options(easyvrui_file_manager PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

add_custom_target(easyvrui_file_manager_asset
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:easyvrui_file_manager>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/file_manager.easyvrui" "${CMAKE_CURRENT_SOURCE_DIR}/file_manager.png" "$<TARGET_FILE_DIR:easyvrui_file_manager>"
    VERBATIM)
add_dependencies(easyvrui_file_manager easyvrui_file_manager_asset)

install(TARGETS easyvrui_file_manager RUNTIME DESTINATION bin)
install(TARGETS easyvrui_volume_query RUNTIME DESTINATION bin)
install(FILES file_manager.easyvrui file_manager.png DESTINATION bin)
