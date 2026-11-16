cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_layout LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")

add_executable(easyvrui_layout src/main.cpp src/standard_104_ui.cpp src/virtual_keyboard.cpp src/keyboard_language.cpp)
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

function(easyvrui_merge_language_pack output_file language)
    set(merged "{}")
    set(key_list)

    foreach(resource_directory IN LISTS ARGN)
        set(path "${resource_directory}/${language}.json")

        if(NOT EXISTS "${path}")
            message(FATAL_ERROR "Language pack is missing: ${path}")
        endif()

        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
        file(READ "${path}" source)
        string(JSON count LENGTH "${source}")
        math(EXPR last "${count} - 1")

        if(last LESS 0)
            continue()
        endif()

        foreach(index RANGE 0 ${last})
            string(JSON key MEMBER "${source}" ${index})
            string(JSON value GET "${source}" "${key}")

            if(key IN_LIST key_list)
                string(JSON previous GET "${merged}" "${key}")

                if(NOT "${previous}" STREQUAL "${value}")
                    message(FATAL_ERROR "Conflicting translation for ${language}: ${key}")
                endif()
            endif()

            list(APPEND key_list "${key}")
            string(REPLACE "\\" "\\\\" encoded "${value}")
            string(REPLACE "\"" "\\\"" encoded "${encoded}")
            string(REPLACE "\n" "\\n" encoded "${encoded}")
            string(REPLACE "\r" "\\r" encoded "${encoded}")
            string(REPLACE "\t" "\\t" encoded "${encoded}")
            string(JSON merged SET "${merged}" "${key}" "\"${encoded}\"")
        endforeach()
    endforeach()

    file(WRITE "${output_file}" "${merged}\n")
endfunction()

set(runtime_language_directory "${CMAKE_CURRENT_BINARY_DIR}/runtime_languages")
file(MAKE_DIRECTORY "${runtime_language_directory}")

if(TARGET easyvrui_language_resource AND TARGET engine_interface_language_resource)
    set(language_source_list "${CMAKE_CURRENT_SOURCE_DIR}/../../../engine/languages" "${CMAKE_CURRENT_SOURCE_DIR}/../../../sdk/engine_interface/languages")
else()
    set(language_source_list "${EASYVRUI_ENGINE_INTERFACE_ROOT}/bin/languages")
endif()

foreach(language en zh ja)
    easyvrui_merge_language_pack("${runtime_language_directory}/${language}.json" "${language}" ${language_source_list})
endforeach()

if(TARGET easyvrui_language_resource AND TARGET engine_interface_language_resource)
    add_custom_target(easyvrui_runtime_language_resource ALL COMMAND ${CMAKE_COMMAND} -E copy_directory "${runtime_language_directory}" "$<TARGET_FILE_DIR:easyvrui_engine>/languages" VERBATIM)
    add_dependencies(easyvrui_language_resource easyvrui_runtime_language_resource)
    add_dependencies(engine_interface_language_resource easyvrui_runtime_language_resource)
    add_dependencies(easyvrui_layout easyvrui_runtime_language_resource)

    if(EASYVRUI_BUILD_TESTS)
        set_property(GLOBAL PROPERTY EASYVRUI_RUNTIME_LANGUAGE_DIRECTORY "${runtime_language_directory}")

        function(easyvrui_finalize_runtime_language_resource)
            if(TARGET migration_keyboard_provider_probe)
                get_property(resource_directory GLOBAL PROPERTY EASYVRUI_RUNTIME_LANGUAGE_DIRECTORY)
                add_custom_target(easyvrui_runtime_language_resource_final ALL COMMAND ${CMAKE_COMMAND} -E copy_directory "${resource_directory}" "$<TARGET_FILE_DIR:migration_keyboard_provider_probe>/languages" VERBATIM)
                add_dependencies(easyvrui_runtime_language_resource_final migration_keyboard_provider_probe)
            endif()
        endfunction()

        cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL easyvrui_finalize_runtime_language_resource)
    endif()
else()
    add_custom_command(TARGET easyvrui_layout POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${runtime_language_directory}" "$<TARGET_FILE_DIR:easyvrui_layout>/languages" VERBATIM)
endif()

install(DIRECTORY "${runtime_language_directory}/" DESTINATION bin/languages)

install(TARGETS easyvrui_layout RUNTIME DESTINATION bin)

include("${CMAKE_CURRENT_LIST_DIR}/cmake/DeployLanguage.cmake")
easyvrui_deploy_keyboard_language(easyvrui_layout)


set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/standard_104_ui.easyvruifrm")
install(FILES "src/standard_104_ui.easyvruifrm" DESTINATION "share/easyvrui/app/layout/standard_104")