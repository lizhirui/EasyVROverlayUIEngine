cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_demo_cpp LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvr_demo_cpp
    main.cpp
    translator_window.cpp
    toolbar_demo_page.cpp
    screen_window.cpp
    driver/screen_list.cpp
    configuration_window.cpp
    demo_scene.cpp
    meter_control.cpp
    drawing_control.cpp
)
target_compile_features(easyvr_demo_cpp PRIVATE cxx_std_20)
easyvr_link_selected_api(easyvr_demo_cpp)
target_link_libraries(easyvr_demo_cpp PRIVATE dxgi)
easyvr_deploy_runtime(easyvr_demo_cpp "${EASYVR_API_LINK_SHARED}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/demo.easyvr" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/demo.easyvr" COPYONLY)

if(MSVC)
    target_compile_options(easyvr_demo_cpp PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvr_demo_cpp RUNTIME DESTINATION bin)
