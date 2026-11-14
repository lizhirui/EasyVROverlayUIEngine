cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_ime_chinese_pinyin LANGUAGES CXX)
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
add_library(easyvr_pinyin_input STATIC src/application_environment.cpp src/ime_language.cpp src/rime_engine.cpp src/rime_ime.cpp src/candidate_window.cpp src/preedit_label.cpp)
target_include_directories(easyvr_pinyin_input PUBLIC src)
target_include_directories(easyvr_pinyin_input SYSTEM PRIVATE "$<TARGET_PROPERTY:easyvr_rime_core,EASYVR_RIME_PRIVATE_INCLUDE_DIRECTORY>")
easyvr_link_selected_api(easyvr_pinyin_input)
target_link_libraries(easyvr_pinyin_input PRIVATE easyvr_rime_core)
target_compile_features(easyvr_pinyin_input PUBLIC cxx_std_20)
target_compile_options(easyvr_pinyin_input PRIVATE /W4 /permissive- /utf-8 /EHsc /bigobj)

add_executable(easyvr_pinyin_rime_deployer src/rime_deployer.cpp)
easyvr_link_selected_api(easyvr_pinyin_rime_deployer)
target_link_libraries(easyvr_pinyin_rime_deployer PRIVATE easyvr_pinyin_input)
target_compile_options(easyvr_pinyin_rime_deployer PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvr_deploy_runtime(easyvr_pinyin_rime_deployer "${EASYVR_API_LINK_SHARED}")
add_executable(easyvr_ime_chinese_pinyin src/main.cpp utf8.manifest)
easyvr_link_selected_api(easyvr_ime_chinese_pinyin)
target_link_libraries(easyvr_ime_chinese_pinyin PRIVATE easyvr_pinyin_input)
target_compile_options(easyvr_ime_chinese_pinyin PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvr_deploy_runtime(easyvr_ime_chinese_pinyin "${EASYVR_API_LINK_SHARED}")
install(TARGETS easyvr_ime_chinese_pinyin RUNTIME DESTINATION bin)
function(easyvr_pinyin_deploy_rime_resource target resource_directory resource_subdirectory schema_id)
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
        COMMAND $<TARGET_FILE:easyvr_pinyin_rime_deployer> "${cache_directory}" "${user_directory}" "${schema_id}"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp_file}"
        DEPENDS easyvr_pinyin_rime_deployer "${resource_manifest}" ${resource_dependency_list}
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

easyvr_pinyin_deploy_rime_resource(easyvr_ime_chinese_pinyin "${CMAKE_CURRENT_LIST_DIR}/resources" "rime/chinese_pinyin" "easyvr_pinyin")

include("${CMAKE_CURRENT_LIST_DIR}/cmake/DeployLanguage.cmake")
easyvr_deploy_pinyin_language(easyvr_ime_chinese_pinyin)
add_dependencies(easyvr_pinyin_input easyvr_ime_chinese_pinyin_language_resource)
