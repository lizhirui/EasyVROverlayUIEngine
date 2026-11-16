cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_task_manager LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvrui_task_manager main.cpp driver/system_memory.cpp task_manager_language.cpp task_manager_window.cpp task_manager_window_ui.cpp)
target_compile_features(easyvrui_task_manager PRIVATE cxx_std_20)
easyvrui_link_selected_api(easyvrui_task_manager)
target_include_directories(easyvrui_task_manager PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
easyvrui_deploy_runtime(easyvrui_task_manager "${EASYVRUI_API_LINK_SHARED}")
add_custom_command(TARGET easyvrui_task_manager POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_LIST_DIR}/task_manager.easyvrui" "$<TARGET_FILE_DIR:easyvrui_task_manager>/task_manager.easyvrui" VERBATIM)
add_custom_command(TARGET easyvrui_task_manager POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_LIST_DIR}/task_manager.png" "$<TARGET_FILE_DIR:easyvrui_task_manager>/task_manager.png" VERBATIM)
add_custom_command(TARGET easyvrui_task_manager POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_LIST_DIR}/languages" "$<TARGET_FILE_DIR:easyvrui_task_manager>/task_manager_languages" VERBATIM)

if(MSVC)
    target_compile_options(easyvrui_task_manager PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvrui_task_manager RUNTIME DESTINATION bin)
install(FILES task_manager.easyvrui task_manager.png DESTINATION bin)
install(DIRECTORY languages/ DESTINATION bin/task_manager_languages)
