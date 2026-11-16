#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

struct filesystem_change_t
{
    std::optional<std::filesystem::path> directory;
    uint64_t revision = 0u;
    bool computer = false;
    bool overflow = false;
    uint32_t error_code = 0u;
};

class filesystem_watcher
{
    private:
        class implementation;
        std::unique_ptr<implementation> state;

    public:
        using callback_t = std::function<void(const filesystem_change_t &)>;

        explicit filesystem_watcher(callback_t callback);
        ~filesystem_watcher();
        filesystem_watcher(const filesystem_watcher &) = delete;
        filesystem_watcher &operator=(const filesystem_watcher &) = delete;
        uint64_t set_directory(std::optional<std::filesystem::path> directory);
        bool wait_until_ready(uint64_t revision, std::chrono::milliseconds timeout);
        void stop();
};