include_guard(GLOBAL)

function(easyvrui_deploy_pinyin_language target)
    set(resource_directory "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../languages")
    add_custom_target(${target}_language_resource
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${resource_directory}" "$<TARGET_FILE_DIR:${target}>/chinese_pinyin_languages"
        VERBATIM)
    add_dependencies(${target} ${target}_language_resource)
    install(DIRECTORY "${resource_directory}/" DESTINATION bin/chinese_pinyin_languages)
endfunction()
