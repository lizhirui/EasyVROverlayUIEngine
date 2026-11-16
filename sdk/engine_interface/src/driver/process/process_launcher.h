#pragma once

#include "engine_interface_api.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace easyvrui
{
    struct process_launch_option_t
    {
        std::filesystem::path working_directory;
        std::vector<std::pair<std::wstring, std::wstring>> environment_list;
    };

    ENGINE_INTERFACE_API uint32_t launch_process(const std::filesystem::path &executable, const std::vector<std::u32string> &argument_list, const process_launch_option_t &option = {});
}