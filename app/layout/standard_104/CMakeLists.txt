cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_layout LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvrui_layout src/main.cpp src/standard_104_ui.cpp src/virtual_keyboard.cpp src/keyboard_language.cpp)
easyvrui_embed_language(easyvrui_layout standard_104)
set_property(TARGET easyvrui_layout PROPERTY EASYVRUI_INSTALL_EXECUTABLE "easyvrui_layout_standard_104.exe")
target_sources(easyvrui_layout PRIVATE src/application_support.cpp)
target_sources(easyvrui_layout PRIVATE src/driver/process_instance.cpp)
if(EASYVRUI_API_LINK_SHARED)
    easyvrui_link_api(easyvrui_layout shared)
else()
    easyvrui_link_api(easyvrui_layout static)
endif()
easyvrui_deploy_runtime(easyvrui_layout "${EASYVRUI_API_LINK_SHARED}")
target_compile_features(easyvrui_layout PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(easyvrui_layout PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

install(TARGETS easyvrui_layout RUNTIME DESTINATION bin)



set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/standard_104_ui.easyvruifrm")
install(FILES "src/standard_104_ui.easyvruifrm" DESTINATION "share/easyvrui/app/layout/standard_104")