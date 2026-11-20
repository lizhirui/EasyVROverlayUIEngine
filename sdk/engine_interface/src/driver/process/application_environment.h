#pragma once

#include "engine_interface_api.h"
#include <filesystem>
#include <string>
#include <vector>

namespace easyvrui
{
    ENGINE_INTERFACE_API std::wstring get_environment_variable(const std::wstring &name);
    ENGINE_INTERFACE_API std::vector<std::wstring> get_command_argument_list();
    ENGINE_INTERFACE_API std::filesystem::path get_process_image_path();
    ENGINE_INTERFACE_API std::filesystem::path get_application_directory();
    ENGINE_INTERFACE_API std::filesystem::path get_framework_directory();
    std::filesystem::path get_installation_directory(const std::filesystem::path &directory);
}