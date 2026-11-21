#pragma once

#include "drive_management.h"
#include <cstdint>
#include <filesystem>
#include <stop_token>
#include <string>

class volume_query
{
    private:
        class implementation;

    public:
        static void refresh_volume(drive_entry_t &drive, std::stop_token stop, const std::filesystem::path &worker_path);
        static int32_t run_worker(const std::wstring &root_path, uint64_t pipe_value);
};