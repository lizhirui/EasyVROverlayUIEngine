cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvrui_form_designer LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")
file(GLOB_RECURSE EASYVRUI_DESIGNER_SOURCE CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
list(APPEND EASYVRUI_DESIGNER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/designer_blank_preview.cpp")
list(REMOVE_DUPLICATES EASYVRUI_DESIGNER_SOURCE)
add_executable(easyvrui_form_designer ${EASYVRUI_DESIGNER_SOURCE})
target_compile_features(easyvrui_form_designer PRIVATE cxx_std_20)
target_include_directories(easyvrui_form_designer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
easyvrui_link_selected_api(easyvrui_form_designer)
easyvrui_deploy_runtime(easyvrui_form_designer "${EASYVRUI_API_LINK_SHARED}")

if(MSVC)
    target_compile_options(easyvrui_form_designer PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

add_custom_target(easyvrui_form_designer_language_resource COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:easyvrui_form_designer>" COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/form_designer.easyvrui" "$<TARGET_FILE_DIR:easyvrui_form_designer>/form_designer.easyvrui" COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/languages" "$<TARGET_FILE_DIR:easyvrui_form_designer>/form_designer_languages" DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/form_designer.easyvrui" "${CMAKE_CURRENT_SOURCE_DIR}/languages/en.json" "${CMAKE_CURRENT_SOURCE_DIR}/languages/zh.json" "${CMAKE_CURRENT_SOURCE_DIR}/languages/ja.json" VERBATIM)
add_dependencies(easyvrui_form_designer easyvrui_form_designer_language_resource)
install(TARGETS easyvrui_form_designer RUNTIME DESTINATION bin)
install(FILES form_designer.easyvrui DESTINATION bin)
install(DIRECTORY languages/ DESTINATION bin/form_designer_languages)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    add_custom_command(TARGET easyvrui_form_designer POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources" "$<TARGET_FILE_DIR:easyvrui_form_designer>/resources" VERBATIM)
    install(DIRECTORY resources/ DESTINATION bin/resources)
endif()


set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_main_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_document_page_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_propertygrid_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_table_dialog_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_image_dialog_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_tree_dialog_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_toolbar_dialog_ui.easyvruifrm"
    "${CMAKE_CURRENT_SOURCE_DIR}/designer_menu_dialog_ui.easyvruifrm"
)
install(FILES
    "designer_main_ui.easyvruifrm"
    "designer_document_page_ui.easyvruifrm"
    "designer_propertygrid_ui.easyvruifrm"
    "designer_table_dialog_ui.easyvruifrm"
    "designer_image_dialog_ui.easyvruifrm"
    "designer_tree_dialog_ui.easyvruifrm"
    "designer_toolbar_dialog_ui.easyvruifrm"
    "designer_menu_dialog_ui.easyvruifrm"
    DESTINATION share/easyvrui/app/form_designer)
