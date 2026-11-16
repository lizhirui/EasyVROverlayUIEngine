cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_ime_english LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvrui_ime_english src/main.cpp src/english_ime.cpp)
target_sources(easyvrui_ime_english PRIVATE src/driver/process_instance.cpp)
if(EASYVRUI_API_LINK_SHARED)
    easyvrui_link_api(easyvrui_ime_english shared)
else()
    easyvrui_link_api(easyvrui_ime_english static)
endif()
easyvrui_deploy_runtime(easyvrui_ime_english "${EASYVRUI_API_LINK_SHARED}")
target_compile_features(easyvrui_ime_english PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(easyvrui_ime_english PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvrui_ime_english RUNTIME DESTINATION bin)
