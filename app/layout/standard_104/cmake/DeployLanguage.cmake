include_guard(GLOBAL)

function(easyvrui_deploy_keyboard_language target)
    set(resource_directory "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../languages")
    add_custom_target(${target}_language_resource
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${resource_directory}" "$<TARGET_FILE_DIR:${target}>/standard_104_languages"
        VERBATIM)
    add_dependencies(${target} ${target}_language_resource)
    install(DIRECTORY "${resource_directory}/" DESTINATION bin/standard_104_languages)
endfunction()
