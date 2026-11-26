#pragma once

#include <cstdint>
#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

enum class drive_type_t
{
    local,
    removable,
    network,
    optical,
    generic
};

struct drive_entry_t
{
    std::filesystem::path path;
    std::wstring label;
    drive_type_t type = drive_type_t::generic;
    uint64_t total_byte_count = 0u;
    uint64_t free_byte_count = 0u;
    bool capacity_available = false;
    bool volume_pending = false;
    std::u32string display_name;
    std::u32string network_target;
    bool volume_query_completed = false;
};

class volume_query;

class drive_management
{
    private:
        static volume_query &get_volume_query();

    public:
        static std::wstring get_byte_count_text(uint64_t byte_count);
        static void refresh_drive_volume(drive_entry_t &drive, std::stop_token stop = {});
        static void prepare_volume_worker(std::stop_token stop);
        static void invalidate_volume_cache();
        static std::vector<drive_entry_t> get_drive_list();
        static std::filesystem::path get_executable_directory();
};