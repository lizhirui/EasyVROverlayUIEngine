cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_screen LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_library(easyvrscreen_core STATIC
    application_support.cpp
    driver/configuration_lock.cpp
    driver/display/display_monitor.cpp
    driver/messagebox.cpp
    screen_application.cpp
    screen_configuration.cpp
    screen_language.cpp
    screen_layout.cpp
    screen_toolbar_checkbox.cpp
    screen_toolbar_icon_button.cpp
    screen_toolbar_panel.cpp
    screen_toolbar_ui.cpp
    screen_toolbar_window.cpp
    screen_window.cpp
    screen_window_ui.cpp)
target_link_libraries(easyvrscreen_core PRIVATE dxgi user32)
easyvrui_embed_language(easyvrscreen_core screen "${CMAKE_CURRENT_SOURCE_DIR}/resources/language")
easyvrui_link_selected_api(easyvrscreen_core)
target_include_directories(easyvrscreen_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(easyvrui_screen main.cpp)
target_link_libraries(easyvrui_screen PRIVATE easyvrscreen_core)
easyvrui_link_selected_api(easyvrui_screen)
easyvrui_deploy_runtime(easyvrui_screen "${EASYVRUI_API_LINK_SHARED}")
set(SCREEN_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/easyvrscreen.easyvrui")
set_property(TARGET easyvrui_screen APPEND PROPERTY LINK_DEPENDS "${SCREEN_MANIFEST}")
add_custom_command(TARGET easyvrui_screen POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SCREEN_MANIFEST}" "$<TARGET_FILE_DIR:easyvrui_screen>/easyvrscreen.easyvrui" VERBATIM)

if(MSVC)
    target_compile_options(easyvrscreen_core PRIVATE /W4 /WX /permissive- /utf-8 /EHsc)
    target_compile_options(easyvrui_screen PRIVATE /W4 /WX /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvrui_screen RUNTIME DESTINATION bin)
install(FILES "${SCREEN_MANIFEST}" DESTINATION bin)
