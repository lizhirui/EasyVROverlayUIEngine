cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_ime_japanese LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/RimeDependency.cmake")

if(EASYVRUI_API_LINK_SHARED)
    set(EASYVRUI_RIME_LINK_TYPE shared)
else()
    set(EASYVRUI_RIME_LINK_TYPE static)
endif()

easyvrui_add_rime_dependency("${EASYVRUI_RIME_LINK_TYPE}")
add_library(easyvrui_japanese_rime STATIC src/application_environment.cpp src/ime_language.cpp src/rime_engine.cpp src/candidate_window.cpp src/japanese_candidate_ui.cpp src/preedit_label.cpp)
target_include_directories(easyvrui_japanese_rime PUBLIC src)
target_include_directories(easyvrui_japanese_rime SYSTEM PRIVATE "$<TARGET_PROPERTY:easyvrui_rime_core,EASYVRUI_RIME_PRIVATE_INCLUDE_DIRECTORY>")
easyvrui_link_selected_api(easyvrui_japanese_rime)
target_link_libraries(easyvrui_japanese_rime PRIVATE easyvrui_rime_core)
target_compile_features(easyvrui_japanese_rime PUBLIC cxx_std_20)
target_compile_options(easyvrui_japanese_rime PRIVATE /W4 /permissive- /utf-8 /EHsc /bigobj)

add_executable(easyvrui_japanese_rime_deployer src/rime_deployer.cpp)
easyvrui_link_selected_api(easyvrui_japanese_rime_deployer)
target_link_libraries(easyvrui_japanese_rime_deployer PRIVATE easyvrui_japanese_rime)
target_compile_options(easyvrui_japanese_rime_deployer PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvrui_deploy_runtime(easyvrui_japanese_rime_deployer "${EASYVRUI_API_LINK_SHARED}")
add_library(easyvrui_japanese_input STATIC src/japanese_composer.cpp src/japanese_input_engine.cpp)
target_include_directories(easyvrui_japanese_input PUBLIC src)
easyvrui_link_selected_api(easyvrui_japanese_input)
target_link_libraries(easyvrui_japanese_input PUBLIC easyvrui_japanese_rime)
target_compile_options(easyvrui_japanese_input PRIVATE /W4 /permissive- /utf-8 /EHsc)
add_executable(easyvrui_ime_japanese src/main.cpp src/japanese_ime.cpp utf8.manifest)
target_sources(easyvrui_ime_japanese PRIVATE src/driver/process_instance.cpp)
easyvrui_link_selected_api(easyvrui_ime_japanese)
target_link_libraries(easyvrui_ime_japanese PRIVATE easyvrui_japanese_input)
target_compile_features(easyvrui_ime_japanese PRIVATE cxx_std_20)
target_compile_options(easyvrui_ime_japanese PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvrui_deploy_runtime(easyvrui_ime_japanese "${EASYVRUI_API_LINK_SHARED}")
function(easyvrui_japanese_deploy_rime_resource target resource_directory resource_subdirectory schema_id)
    if(NOT resource_subdirectory MATCHES "^rime/[A-Za-z0-9_-]+$")
        message(FATAL_ERROR "Rime resource destination must be rime/<application_name>")
    endif()

    set(cache_directory "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_resource")
    set(user_directory "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_build_user")
    set(stamp_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_resource.stamp")
    set(resource_manifest "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_resource.list")
    file(GLOB_RECURSE resource_dependency_list CONFIGURE_DEPENDS "${resource_directory}/*")
    file(GENERATE OUTPUT "${resource_manifest}" CONTENT "${resource_dependency_list}")
    add_custom_command(OUTPUT "${stamp_file}"
        BYPRODUCTS "${cache_directory}/build/${schema_id}.schema.yaml"
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${cache_directory}" "${user_directory}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${resource_directory}" "${cache_directory}"
        COMMAND $<TARGET_FILE:easyvrui_japanese_rime_deployer> "${cache_directory}" "${user_directory}" "${schema_id}"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp_file}"
        DEPENDS easyvrui_japanese_rime_deployer "${resource_manifest}" ${resource_dependency_list}
        COMMENT "Precompiling Rime resource ${schema_id}"
        VERBATIM)
    add_custom_target(${target}_rime_resource DEPENDS "${stamp_file}")
    add_dependencies(${target} ${target}_rime_resource)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${stamp_file}")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:${target}>/${resource_subdirectory}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${cache_directory}" "$<TARGET_FILE_DIR:${target}>/${resource_subdirectory}"
        VERBATIM)
    install(DIRECTORY "${cache_directory}/" DESTINATION "bin/${resource_subdirectory}")
endfunction()

easyvrui_japanese_deploy_rime_resource(easyvrui_ime_japanese "${CMAKE_CURRENT_LIST_DIR}/resources" "rime/japanese" "easyvrui_japanese")
add_custom_command(TARGET easyvrui_ime_japanese POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_LIST_DIR}/resource_origin.json" "$<TARGET_FILE_DIR:easyvrui_ime_japanese>/rime/japanese/resource_origin.json" VERBATIM)
set_property(TARGET easyvrui_ime_japanese APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/resource_origin.json")
install(TARGETS easyvrui_ime_japanese RUNTIME DESTINATION bin)
install(FILES resource_origin.json DESTINATION bin/rime/japanese)

include("${CMAKE_CURRENT_LIST_DIR}/cmake/DeployLanguage.cmake")
easyvrui_deploy_japanese_language(easyvrui_ime_japanese)
add_dependencies(easyvrui_japanese_rime easyvrui_ime_japanese_language_resource)


set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/japanese_candidate_ui.easyvruifrm")
install(FILES "src/japanese_candidate_ui.easyvruifrm" DESTINATION "share/easyvrui/app/ime/jp/easyvrui_japanese")