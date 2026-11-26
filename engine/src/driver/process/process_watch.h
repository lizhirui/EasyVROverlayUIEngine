#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <memory>
#include <utility>

using std::unique_ptr;

struct process_identity_t
{
    uint32_t id = 0u;
    uint64_t created = 0u;

    bool operator==(const process_identity_t &other) const = default;
};

struct process_launch_option_t
{
    std::filesystem::path working_directory;
    std::vector<std::pair<std::wstring, std::wstring>> environment_list;
    bool run_as_administrator = false;
    bool allow_elevation_prompt = true;
};

class process_watch
{
    private:
        class implementation;
        unique_ptr<implementation> state;

    public:
        explicit process_watch(uint32_t pid);
        process_watch(const std::filesystem::path &executable, const std::vector<std::u32string> &argument_list, const process_launch_option_t &option = {});
        process_watch(const process_watch &) = delete;
        ~process_watch();
        process_watch &operator=(const process_watch &) = delete;
        bool is_alive() const;
        bool wait_for_exit(std::chrono::milliseconds timeout) const noexcept;
        bool request_termination() noexcept;
        bool terminate() noexcept;
        std::filesystem::path get_executable_path() const;
        uint32_t get_pid() const;
        uint64_t get_creation_time() const;
        static void stop_existing_instance_list(const std::filesystem::path &binary, uint32_t session);
};