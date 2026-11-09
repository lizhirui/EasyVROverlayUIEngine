#pragma once

#include <filesystem>
#include <string>

std::filesystem::path get_user_directory();
std::filesystem::path get_user_data_directory(const std::u32string &application_name);
std::filesystem::path get_resource_directory(const std::u32string &resource_name);