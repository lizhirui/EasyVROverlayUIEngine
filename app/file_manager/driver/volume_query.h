#pragma once

#include "drive_management.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stop_token>
#include <string>

struct volume_request_t
{
    std::array<wchar_t, 260u> root{};
};

struct volume_reply_t
{
    enum class status_t : uint32_t
    {
        unavailable,
        available,
        failed
    };

    static constexpr uint32_t SIGNATURE = 0x56514c31u;
    static constexpr uint32_t READY_SIGNATURE = 0x56515244u;
    uint32_t signature = SIGNATURE;
    status_t status = status_t::failed;
    uint64_t total_byte_count = 0u;
    uint64_t free_byte_count = 0u;
    std::array<wchar_t, 261u> label{};
};

class volume_query
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        static constexpr std::size_t WORKER_COUNT = 4u;

        explicit volume_query(const std::filesystem::path &worker_path);
        ~volume_query();
        void prepare_worker(std::stop_token stop = {});
        void refresh_volume(drive_entry_t &drive, std::stop_token stop = {});
        void invalidate_cache();
        static int32_t run_worker();
};