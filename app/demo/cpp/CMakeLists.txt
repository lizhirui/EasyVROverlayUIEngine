cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_demo_cpp LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvrui_demo_cpp
    main.cpp
    translator_window_ui.cpp
    configuration_window_ui.cpp
    screen_window_ui.cpp
    translator_window.cpp
    toolbar_demo_page.cpp
    screen_window.cpp
    driver/screen_list.cpp
    configuration_window.cpp
    demo_scene.cpp
    meter_control.cpp
    drawing_control.cpp
)
target_sources(easyvrui_demo_cpp PRIVATE application_support.cpp)
target_compile_features(easyvrui_demo_cpp PRIVATE cxx_std_20)
easyvrui_link_selected_api(easyvrui_demo_cpp)
target_link_libraries(easyvrui_demo_cpp PRIVATE dxgi)
easyvrui_deploy_runtime(easyvrui_demo_cpp "${EASYVRUI_API_LINK_SHARED}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/demo.easyvrui" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/demo.easyvrui" COPYONLY)

if(MSVC)
    target_compile_options(easyvrui_demo_cpp PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvrui_demo_cpp RUNTIME DESTINATION bin)

set(DEMO_UI_FORM_LIST translator_window_ui.easyvruifrm configuration_window_ui.easyvruifrm screen_window_ui.easyvruifrm)
set_source_files_properties(${DEMO_UI_FORM_LIST} PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(easyvrui_demo_cpp PRIVATE ${DEMO_UI_FORM_LIST})
if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    set_property(TARGET easyvrui_demo_cpp PROPERTY EASYVRUI_INSTALL_SOURCE_RESOURCE_LIST "resources")
    add_custom_target(easyvrui_demo_cpp_design_resource
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources" "$<TARGET_FILE_DIR:easyvrui_demo_cpp>/resources"
        VERBATIM)
    add_dependencies(easyvrui_demo_cpp easyvrui_demo_cpp_design_resource)
    install(DIRECTORY resources/ DESTINATION bin/resources)
endif()