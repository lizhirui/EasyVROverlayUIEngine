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
        bool run_as_administrator = false;
    };

    ENGINE_INTERFACE_API uint32_t launch_process(const std::filesystem::path &executable, const std::vector<std::u32string> &argument_list, const process_launch_option_t &option = {});
    bool get_process_is_administrator();
    void open_process_path(const std::filesystem::path &path, bool run_as_administrator);
    bool get_path_requires_administrator(const std::filesystem::path &path);
}