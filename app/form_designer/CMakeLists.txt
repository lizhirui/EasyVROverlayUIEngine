cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(easyvr_form_designer LANGUAGES CXX)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../sdk/engine_interface/cmake/EngineInterfaceApplication.cmake")
file(GLOB_RECURSE EASYVR_DESIGNER_SOURCE CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(easyvr_form_designer ${EASYVR_DESIGNER_SOURCE})
target_compile_features(easyvr_form_designer PRIVATE cxx_std_20)
target_include_directories(easyvr_form_designer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
easyvr_link_selected_api(easyvr_form_designer)
easyvr_deploy_runtime(easyvr_form_designer "${EASYVR_API_LINK_SHARED}")

if(MSVC)
    target_compile_options(easyvr_form_designer PRIVATE /W4 /permissive- /utf-8 /EHsc)
endif()

add_custom_target(easyvr_form_designer_language_resource COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:easyvr_form_designer>" COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/form_designer.easyvr" "$<TARGET_FILE_DIR:easyvr_form_designer>/form_designer.easyvr" COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/languages" "$<TARGET_FILE_DIR:easyvr_form_designer>/form_designer_languages" DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/form_designer.easyvr" "${CMAKE_CURRENT_SOURCE_DIR}/languages/en.json" "${CMAKE_CURRENT_SOURCE_DIR}/languages/zh.json" "${CMAKE_CURRENT_SOURCE_DIR}/languages/ja.json" VERBATIM)
add_dependencies(easyvr_form_designer easyvr_form_designer_language_resource)
install(TARGETS easyvr_form_designer RUNTIME DESTINATION bin)
install(FILES form_designer.easyvr DESTINATION bin)
install(DIRECTORY languages/ DESTINATION bin/form_designer_languages)
