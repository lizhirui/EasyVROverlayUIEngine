cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_ime_chinese_pinyin LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/../../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/RimeDependency.cmake")

if(EASYVRUI_API_LINK_SHARED)
    set(EASYVRUI_RIME_LINK_TYPE shared)
else()
    set(EASYVRUI_RIME_LINK_TYPE static)
endif()

easyvrui_pinyin_add_rime_dependency("${EASYVRUI_RIME_LINK_TYPE}")
add_library(easyvrui_pinyin_input STATIC src/application_environment.cpp src/ime_language.cpp src/rime_engine.cpp src/rime_ime.cpp src/candidate_window.cpp src/pinyin_candidate_ui.cpp src/preedit_label.cpp)
easyvrui_embed_language(easyvrui_pinyin_input pinyin)
target_sources(easyvrui_pinyin_input PRIVATE src/application_support.cpp)
target_include_directories(easyvrui_pinyin_input PUBLIC src)
target_include_directories(easyvrui_pinyin_input SYSTEM PRIVATE "$<TARGET_PROPERTY:easyvrui_pinyin_rime_core,EASYVRUI_RIME_PRIVATE_INCLUDE_DIRECTORY>")
easyvrui_link_selected_api(easyvrui_pinyin_input)
target_link_libraries(easyvrui_pinyin_input PRIVATE easyvrui_pinyin_rime_core)
target_compile_features(easyvrui_pinyin_input PUBLIC cxx_std_20)
target_compile_options(easyvrui_pinyin_input PRIVATE /W4 /permissive- /utf-8 /EHsc /bigobj)

add_executable(easyvrui_pinyin_rime_deployer src/rime_deployer.cpp utf8.manifest)
easyvrui_link_selected_api(easyvrui_pinyin_rime_deployer)
target_link_libraries(easyvrui_pinyin_rime_deployer PRIVATE easyvrui_pinyin_input)
target_compile_options(easyvrui_pinyin_rime_deployer PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvrui_deploy_runtime(easyvrui_pinyin_rime_deployer "${EASYVRUI_API_LINK_SHARED}")
add_executable(easyvrui_ime_chinese_pinyin src/main.cpp utf8.manifest)
set_property(TARGET easyvrui_ime_chinese_pinyin PROPERTY EASYVRUI_INSTALL_BUILD_RESOURCE_LIST "rime/chinese_pinyin")
target_sources(easyvrui_ime_chinese_pinyin PRIVATE src/driver/process_instance.cpp)
easyvrui_link_selected_api(easyvrui_ime_chinese_pinyin)
target_link_libraries(easyvrui_ime_chinese_pinyin PRIVATE easyvrui_pinyin_input)
target_compile_options(easyvrui_ime_chinese_pinyin PRIVATE /W4 /permissive- /utf-8 /EHsc)
easyvrui_deploy_runtime(easyvrui_ime_chinese_pinyin "${EASYVRUI_API_LINK_SHARED}")
install(TARGETS easyvrui_ime_chinese_pinyin RUNTIME DESTINATION bin)
function(easyvrui_pinyin_deploy_rime_resource target resource_directory resource_subdirectory schema_id)
    if(NOT resource_subdirectory MATCHES "^rime/[A-Za-z0-9_-]+$")
        message(FATAL_ERROR "Rime resource destination must be rime/<application_name>")
    endif()

    set(cache_directory "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_resource")
    set(user_directory "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_build_user")
    set(stamp_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_resource.stamp")
    set(resource_manifest "${CMAKE_CURRENT_BINARY_DIR}/${target}_rime_resource.list")
    file(GLOB_RECURSE resource_dependency_list CONFIGURE_DEPENDS "${resource_directory}/*")
    set(grammar_script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/cmake/AssembleGrammar.cmake")
    set(grammar_directory "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/grammar")
    file(GLOB grammar_part_list CONFIGURE_DEPENDS "${grammar_directory}/*.part")
    file(GENERATE OUTPUT "${resource_manifest}" CONTENT "${resource_dependency_list}")
    add_custom_command(OUTPUT "${stamp_file}"
        BYPRODUCTS "${cache_directory}/build/${schema_id}.schema.yaml" "${cache_directory}/wanxiang-lts-zh-hans.gram"
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${cache_directory}" "${user_directory}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${resource_directory}" "${cache_directory}"
        COMMAND ${CMAKE_COMMAND} "-DPART_DIRECTORY=${grammar_directory}" "-DOUTPUT_DIRECTORY=${cache_directory}" -P "${grammar_script}"
        COMMAND $<TARGET_FILE:easyvrui_pinyin_rime_deployer> "${cache_directory}" "${user_directory}" "${schema_id}"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp_file}"
        DEPENDS easyvrui_pinyin_rime_deployer "${resource_manifest}" "${grammar_script}" ${resource_dependency_list} ${grammar_part_list}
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

easyvrui_pinyin_deploy_rime_resource(easyvrui_ime_chinese_pinyin "${CMAKE_CURRENT_LIST_DIR}/resources" "rime/chinese_pinyin" "easyvrui_pinyin")



set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/pinyin_candidate_ui.easyvruifrm")
install(FILES "src/pinyin_candidate_ui.easyvruifrm" DESTINATION "share/easyvrui/app/ime/cn/easyvrui_pinyin")
