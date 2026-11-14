cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_ime_english LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvr_ime_english src/main.cpp src/english_ime.cpp)
if(EASYVR_API_LINK_SHARED)
    easyvr_link_api(easyvr_ime_english shared)
else()
    easyvr_link_api(easyvr_ime_english static)
endif()
easyvr_deploy_runtime(easyvr_ime_english "${EASYVR_API_LINK_SHARED}")
target_compile_features(easyvr_ime_english PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(easyvr_ime_english PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvr_ime_english RUNTIME DESTINATION bin)
