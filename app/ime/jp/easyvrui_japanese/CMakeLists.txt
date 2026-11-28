cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_ime_japanese LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
# The native test coordinator queries the runtime properties of this UI library by name.
add_library(easyvrui_japanese_rime STATIC src/application_support.cpp src/application_environment.cpp src/ime_language.cpp src/candidate_window.cpp src/japanese_candidate_ui.cpp src/preedit_label.cpp)
easyvrui_embed_language(easyvrui_japanese_rime japanese)
target_include_directories(easyvrui_japanese_rime PUBLIC src)
target_compile_features(easyvrui_japanese_rime PUBLIC cxx_std_20)
easyvrui_link_selected_api(easyvrui_japanese_rime)
target_compile_options(easyvrui_japanese_rime PRIVATE /W4 /permissive- /utf-8 /EHsc)
add_library(easyvrui_japanese_input STATIC src/kana_decoder.cpp src/japanese_composer.cpp src/japanese_input_engine.cpp)
target_compile_features(easyvrui_japanese_input PUBLIC cxx_std_20)
target_link_libraries(easyvrui_japanese_input PUBLIC easyvrui_japanese_rime)
easyvrui_link_selected_api(easyvrui_japanese_input)
target_compile_options(easyvrui_japanese_input PRIVATE /W4 /permissive- /utf-8 /EHsc)
add_executable(easyvrui_ime_japanese src/main.cpp src/japanese_ime.cpp utf8.manifest)
set_property(TARGET easyvrui_ime_japanese PROPERTY EASYVRUI_INSTALL_BUILD_RESOURCE_LIST "rime/japanese")
target_sources(easyvrui_ime_japanese PRIVATE src/driver/process_instance.cpp)
easyvrui_link_selected_api(easyvrui_ime_japanese)
target_link_libraries(easyvrui_ime_japanese PRIVATE easyvrui_japanese_input)
target_compile_features(easyvrui_ime_japanese PRIVATE cxx_std_20)
target_compile_options(easyvrui_ime_japanese PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvrui_deploy_runtime(easyvrui_ime_japanese "${EASYVRUI_API_LINK_SHARED}")
set(resource_directory "${CMAKE_CURRENT_BINARY_DIR}/japanese_resource")
file(GLOB source_list CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dictionary_source/*.gz")
set(resource_list resources/NOTICE resources/romanji-hiragana.tsv resources/kana-canonical.tsv resource_origin.json)
add_custom_command(OUTPUT "${resource_directory}/dictionary.bin"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${resource_directory}"
    COMMAND Python3::Interpreter compile_dictionary.py dictionary_source "${resource_directory}/dictionary.bin"
    DEPENDS compile_dictionary.py resource_origin.json ${source_list}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM)
add_custom_target(easyvrui_japanese_resource DEPENDS "${resource_directory}/dictionary.bin")
add_dependencies(easyvrui_ime_japanese easyvrui_japanese_resource)
set_property(TARGET easyvrui_ime_japanese APPEND PROPERTY LINK_DEPENDS "${resource_directory}/dictionary.bin")
foreach(resource IN LISTS resource_list)
    set_property(TARGET easyvrui_ime_japanese APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${resource}")
endforeach()
add_custom_command(TARGET easyvrui_ime_japanese POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:easyvrui_ime_japanese>/rime/japanese"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:easyvrui_ime_japanese>/rime/japanese"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${resource_list} "${resource_directory}/dictionary.bin" "$<TARGET_FILE_DIR:easyvrui_ime_japanese>/rime/japanese"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
install(TARGETS easyvrui_ime_japanese RUNTIME DESTINATION bin)
install(FILES ${resource_list} "${resource_directory}/dictionary.bin" DESTINATION bin/rime/japanese)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/japanese_candidate_ui.easyvruifrm")
install(FILES "src/japanese_candidate_ui.easyvruifrm" DESTINATION "share/easyvrui/app/ime/jp/easyvrui_japanese")
