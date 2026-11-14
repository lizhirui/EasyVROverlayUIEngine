#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

using std::u32string;
uint32_t get_current_process_id();
std::filesystem::path get_application_path();
std::filesystem::path get_application_directory();
std::wstring get_environment_value(const std::wstring &name);
std::filesystem::path get_python_executable();
u32string get_preferred_language();
void write_configuration_file(const std::filesystem::path &path, const std::string &text);