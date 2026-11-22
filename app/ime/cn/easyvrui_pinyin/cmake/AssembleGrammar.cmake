cmake_minimum_required(VERSION 3.24)
file(READ "${OUTPUT_DIRECTORY}/resource_origin.json" origin)
string(JSON file_name GET "${origin}" model file)
string(JSON expected_digest GET "${origin}" model sha256)
string(JSON part_count LENGTH "${origin}" model part_list)
math(EXPR last_part "${part_count} - 1")
set(input_list "")

foreach(index RANGE 0 ${last_part})
    string(JSON part_path GET "${origin}" model part_list ${index} path)
    cmake_path(GET part_path FILENAME part_name)
    list(APPEND input_list "${PART_DIRECTORY}/${part_name}")
endforeach()

set(model_file "${OUTPUT_DIRECTORY}/${file_name}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E cat -- ${input_list} OUTPUT_FILE "${model_file}.tmp" COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${model_file}.tmp" actual_digest)

if(NOT actual_digest STREQUAL expected_digest)
    message(FATAL_ERROR "The assembled Pinyin grammar does not match the recorded SHA-256")
endif()

file(RENAME "${model_file}.tmp" "${model_file}")
