cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_ime_japanese LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/RimeDependency.cmake")

if(EASYVR_API_LINK_SHARED)
    set(EASYVR_RIME_LINK_KIND shared)
else()
    set(EASYVR_RIME_LINK_KIND static)
endif()

easyvr_add_rime_dependency("${EASYVR_RIME_LINK_KIND}")
add_library(easyvr_japanese_rime STATIC src/application_environment.cpp src/ime_language.cpp src/rime_engine.cpp src/candidate_window.cpp src/preedit_label.cpp)
target_include_directories(easyvr_japanese_rime PUBLIC src)
target_include_directories(easyvr_japanese_rime SYSTEM PRIVATE "$<TARGET_PROPERTY:easyvr_rime_core,EASYVR_RIME_PRIVATE_INCLUDE_DIRECTORY>")
easyvr_link_selected_api(easyvr_japanese_rime)
target_link_libraries(easyvr_japanese_rime PRIVATE easyvr_rime_core)
target_compile_features(easyvr_japanese_rime PUBLIC cxx_std_20)
target_compile_options(easyvr_japanese_rime PRIVATE /W4 /permissive- /utf-8 /EHsc /bigobj)

add_executable(easyvr_japanese_rime_deployer src/rime_deployer.cpp)
easyvr_link_selected_api(easyvr_japanese_rime_deployer)
target_link_libraries(easyvr_japanese_rime_deployer PRIVATE easyvr_japanese_rime)
target_compile_options(easyvr_japanese_rime_deployer PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvr_deploy_runtime(easyvr_japanese_rime_deployer "${EASYVR_API_LINK_SHARED}")
add_library(easyvr_japanese_input STATIC src/japanese_composer.cpp src/japanese_input_engine.cpp)
target_include_directories(easyvr_japanese_input PUBLIC src)
easyvr_link_selected_api(easyvr_japanese_input)
target_link_libraries(easyvr_japanese_input PUBLIC easyvr_japanese_rime)
target_compile_options(easyvr_japanese_input PRIVATE /W4 /permissive- /utf-8 /EHsc)
add_executable(easyvr_ime_japanese src/main.cpp src/japanese_ime.cpp utf8.manifest)
easyvr_link_selected_api(easyvr_ime_japanese)
target_link_libraries(easyvr_ime_japanese PRIVATE easyvr_japanese_input)
target_compile_features(easyvr_ime_japanese PRIVATE cxx_std_20)
target_compile_options(easyvr_ime_japanese PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvr_deploy_runtime(easyvr_ime_japanese "${EASYVR_API_LINK_SHARED}")
function(easyvr_japanese_deploy_rime_resource target resource_directory resource_subdirectory schema_id)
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
        COMMAND $<TARGET_FILE:easyvr_japanese_rime_deployer> "${cache_directory}" "${user_directory}" "${schema_id}"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp_file}"
        DEPENDS easyvr_japanese_rime_deployer "${resource_manifest}" ${resource_dependency_list}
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

easyvr_japanese_deploy_rime_resource(easyvr_ime_japanese "${CMAKE_CURRENT_LIST_DIR}/resources" "rime/japanese" "easyvr_japanese")
add_custom_command(TARGET easyvr_ime_japanese POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_LIST_DIR}/resource_origin.json" "$<TARGET_FILE_DIR:easyvr_ime_japanese>/rime/japanese/resource_origin.json" VERBATIM)
set_property(TARGET easyvr_ime_japanese APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/resource_origin.json")
install(TARGETS easyvr_ime_japanese RUNTIME DESTINATION bin)
install(FILES resource_origin.json DESTINATION bin/rime/japanese)

include("${CMAKE_CURRENT_LIST_DIR}/cmake/DeployLanguage.cmake")
easyvr_deploy_japanese_language(easyvr_ime_japanese)
add_dependencies(easyvr_japanese_rime easyvr_ime_japanese_language_resource)
