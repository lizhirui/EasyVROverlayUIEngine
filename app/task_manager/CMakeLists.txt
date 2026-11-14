cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_task_manager LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvr_task_manager main.cpp driver/system_memory.cpp task_manager_language.cpp task_manager_window.cpp)
target_compile_features(easyvr_task_manager PRIVATE cxx_std_20)
easyvr_link_selected_api(easyvr_task_manager)
target_include_directories(easyvr_task_manager PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
easyvr_deploy_runtime(easyvr_task_manager "${EASYVR_API_LINK_SHARED}")
add_custom_command(TARGET easyvr_task_manager POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_LIST_DIR}/task_manager.easyvr" "$<TARGET_FILE_DIR:easyvr_task_manager>/task_manager.easyvr" VERBATIM)
add_custom_command(TARGET easyvr_task_manager POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_LIST_DIR}/task_manager.png" "$<TARGET_FILE_DIR:easyvr_task_manager>/task_manager.png" VERBATIM)
add_custom_command(TARGET easyvr_task_manager POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_LIST_DIR}/languages" "$<TARGET_FILE_DIR:easyvr_task_manager>/task_manager_languages" VERBATIM)

if(MSVC)
    target_compile_options(easyvr_task_manager PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvr_task_manager RUNTIME DESTINATION bin)
install(FILES task_manager.easyvr task_manager.png DESTINATION bin)
install(DIRECTORY languages/ DESTINATION bin/task_manager_languages)
