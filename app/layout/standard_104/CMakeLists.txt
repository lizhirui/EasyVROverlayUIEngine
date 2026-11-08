cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_layout LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/EasyVRApplication.cmake")

add_executable(easyvr_layout src/main.cpp src/virtual_keyboard.cpp)
if(EASYVR_API_LINK_SHARED)
    easyvr_link_api(easyvr_layout shared)
else()
    easyvr_link_api(easyvr_layout static)
endif()
easyvr_deploy_runtime(easyvr_layout "${EASYVR_API_LINK_SHARED}")
target_compile_features(easyvr_layout PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(easyvr_layout PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

add_custom_command(TARGET easyvr_layout POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/languages" "$<TARGET_FILE_DIR:easyvr_layout>/languages" VERBATIM)
install(DIRECTORY languages/ DESTINATION bin/languages)

install(TARGETS easyvr_layout RUNTIME DESTINATION bin)
