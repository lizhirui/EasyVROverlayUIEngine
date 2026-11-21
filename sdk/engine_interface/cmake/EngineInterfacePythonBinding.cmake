include_guard(GLOBAL)
option(EASYVRUI_PYTHON_LINK_SHARED "Link the Python API through engine_interface.dll" OFF)
include("${CMAKE_CURRENT_LIST_DIR}/EngineInterfaceApplication.cmake")
set(EASYVRUI_PYTHON_API_DIRECTORY "${EASYVRUI_SDK_DIRECTORY}/api/python" CACHE PATH "Directory containing the independent Python API source")
if(NOT EXISTS "${EASYVRUI_PYTHON_API_DIRECTORY}/third_party/pybind11/include/pybind11/pybind11.h")
    message(FATAL_ERROR "Missing pybind11 headers in ${EASYVRUI_PYTHON_API_DIRECTORY}/third_party/pybind11/include")
endif()
find_package(Python3 3.11 COMPONENTS Interpreter Development.Module REQUIRED)
file(GLOB API_PYTHON_SOURCE_LIST CONFIGURE_DEPENDS "${EASYVRUI_PYTHON_API_DIRECTORY}/src/*.cpp")
Python3_add_library(engine_interface_native MODULE WITH_SOABI ${API_PYTHON_SOURCE_LIST})
target_include_directories(engine_interface_native PRIVATE "${EASYVRUI_PYTHON_API_DIRECTORY}/src")
target_include_directories(engine_interface_native SYSTEM PRIVATE "${EASYVRUI_PYTHON_API_DIRECTORY}/third_party/pybind11/include")
if(EASYVRUI_PYTHON_LINK_SHARED)
    easyvrui_link_api(engine_interface_native shared)
else()
    easyvrui_link_api(engine_interface_native static)
endif()
target_link_libraries(engine_interface_native PRIVATE Python3::Module)
set_target_properties(engine_interface_native PROPERTIES SUFFIX ".pyd" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
target_compile_options(engine_interface_native PRIVATE /W4 /permissive- /utf-8 /EHsc /bigobj)
easyvrui_deploy_runtime(engine_interface_native "${EASYVRUI_PYTHON_LINK_SHARED}")
install(TARGETS engine_interface_native LIBRARY DESTINATION bin)
string(CONFIGURE [=[
{
    "link_shared": $<IF:$<BOOL:@EASYVRUI_PYTHON_LINK_SHARED@>,true,false>
}
]=] ENGINE_INTERFACE_NATIVE_DESCRIPTOR @ONLY)
file(GENERATE OUTPUT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/engine_interface_native.json" CONTENT "${ENGINE_INTERFACE_NATIVE_DESCRIPTOR}")
add_custom_target(engine_interface_python_runtime
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/synchronize_sdk_tree.py" --source "${EASYVRUI_PYTHON_API_DIRECTORY}/easyvrui" --target "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/easyvrui" --managed-root "${CMAKE_BINARY_DIR}"
    VERBATIM
)
add_dependencies(engine_interface_native engine_interface_python_runtime)
set(EASYVRUI_PYTHON_INSTALL_PACKAGE_CODE [=[
execute_process(COMMAND "@Python3_EXECUTABLE@" "@CMAKE_CURRENT_LIST_DIR@/synchronize_sdk_tree.py" --source "@EASYVRUI_PYTHON_API_DIRECTORY@/easyvrui" --target "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/easyvrui" --managed-root "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}" RESULT_VARIABLE package_result)
if(NOT package_result EQUAL 0)
    message(FATAL_ERROR "Failed to replace the managed Python SDK package")
endif()
]=])
string(CONFIGURE "${EASYVRUI_PYTHON_INSTALL_PACKAGE_CODE}" EASYVRUI_PYTHON_INSTALL_PACKAGE_CODE @ONLY)
install(CODE "${EASYVRUI_PYTHON_INSTALL_PACKAGE_CODE}")
install(FILES "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/engine_interface_native.json" DESTINATION bin)
