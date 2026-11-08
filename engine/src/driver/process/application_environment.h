#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

using std::u32string;
uint32_t get_current_process_id();
std::filesystem::path get_application_path();
std::filesystem::path get_application_directory();
u32string get_preferred_language();